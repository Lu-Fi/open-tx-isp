#!/bin/sh
# openimp #1308 (beyond vendor, user OK 2026-12-09; T40 is #1254 in check_t40_procfs_1103.sh): the isp-w02 snapraw
# timeout disarms the VIC MDMA and waits 100 ms before the capture buffer is freed, on T41, T21 and T31.
# usage: check_snapraw_timeout_1308.sh [--mutate] <driver dir>
MUT=0; [ "$1" = --mutate ] && { MUT=1; shift; }
D=${1:-../driver}
chk() {
  python3 -I - "$1" "$2" "$3" <<'PY'
import re, sys
t41, t21, t31 = (open(p).read() for p in sys.argv[1:4])
def body(s, name):
    m = re.search(r'\n[a-z_0-9 *]*\b' + name + r'\([^;{]*\)\s*\{(.*?)\n\}', s, re.S)
    return m.group(1) if m else ''
b41 = body(t41, 't41_isp_vic_cmd_set')
c = [
 ('t41 disarm helper', re.search(r'r\[0x300 / 4\] = 0;\s*r\[0x308 / 4\] = 0;\s*msleep\(100\);', body(t41, 't41_snap_mdma_disarm'))),
 ('t41 wait result 0 marks armed', re.search(r'if \(w == 0\)[^\n]*\n\s*armed = 1;', b41)),
 ('t41 tmo marks armed', re.search(r'private_seq_printf\(m, t41w_tmo\);\s*vic_mdma_bypass_onoff = 0;[^\n]*\n\s*armed = 1;', b41)),
 ('t41 disarm before the MDNS free', re.search(r'if \(armed\) \{[^}]*t41_snap_mdma_disarm\(vic\);[^}]*\}\s*if \(t41_snapraw_mode == 2\)', b41)),
 ('t41 disarm before the release free', re.search(r'release:[^\n]*\n\s*if \(armed\)\s*t41_snap_mdma_disarm\(vic\);', b41)),
 ('t21 timeout disarms + grace', re.search(r'reg\[0x200 / 4\] = 0;\s*reg\[0x208 / 4\] = 0;\s*msleep\(100\);\s*return -ETIMEDOUT;', body(t21, 't21w_vic_mdma'))),
 ('t31 timeout disarms + grace on one line', re.search(r'seq_printf\(seq, "snapraw timeout!\\n"\); \{ void __iomem \*r_ = [^\n]*writel\(0, r_ \+ 0x300\); writel\(0, r_ \+ 0x308\); msleep\(100\);', t31)),
]
bad = [n for n, ok in c if not ok]
print("snapraw_timeout_1308:", "ok" if not bad else "FAIL " + ",".join(bad))
sys.exit(1 if bad else 0)
PY
}
F41=$D/t41/tx_isp_t41_recovered.c; F21=$D/t21/tx_isp_t21_recovered.c; F31=$D/t31/tx_isp_vic.c
chk "$F41" "$F21" "$F31" || exit 1
[ $MUT = 1 ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; n=0
for m in "41|s/^\t\tt41_snap_mdma_disarm(vic);\t\t\t\t\/\* #1308, beyond vendor \*\/\$//" \
         "41|s/^\t\t\t\t\tarmed = 1;\$//" \
         "21|s/^\treg\[0x208 \/ 4\] = 0;\$//" \
         "31|s/ writel(0, r_ + 0x300);//"; do
  n=$((n + 1)); soc=${m%%|*}; e=${m#*|}
  cp "$F41" $T/41.c; cp "$F21" $T/21.c; cp "$F31" $T/31.c
  sed -i "$e" $T/$soc.c
  if cmp -s $T/$soc.c "$( [ $soc = 41 ] && echo $F41 || { [ $soc = 21 ] && echo $F21 || echo $F31; } )"; then echo "snapraw_timeout_1308: mutation $n did not apply"; exit 1; fi
  chk $T/41.c $T/21.c $T/31.c >/dev/null && { echo "snapraw_timeout_1308: mutation $n not detected"; exit 1; }
done
echo "snapraw_timeout_1308: $n mutations detected"
