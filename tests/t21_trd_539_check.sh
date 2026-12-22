#!/bin/sh
# t21_trd_539_check.sh [--mutate]   (Lu-Fi/openimp#539 T21 de-lift translator tr-t21d-1222, #1773, #1778)
# Source guard of the stock-equal forms proven by oracle_auto (tools/ko_emu/hand_t21 specs) against tx-isp-t21.ko:
#   __fill_v4l2_buffer @0x73ec: returns the state unless DONE/ERROR (#1773; was 0)
#   isp_vic_frd_show   @0x106c: signed i < err_all, at most 1000 log lines (#1778; was unsigned)
#   tisp_dmsc_sp_d_sigma_3_np_cfg @0x18b78: 16 sigma words packed 5 bits apart into 0x10b4/0x10b8/0x10bc
#   hand_t21 specs: buffer states 0..7 for __fill_v4l2_buffer, &tx_isp_notify as PTRSYM for tx_isp_module_init
# --mutate: every source mutant must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_recovered.c
HD=$H/../tools/ko_emu/hand_t21
guard() {
	python3 - "$1" "$2" <<'PY'
import sys
s = open(sys.argv[1]).read(); hd = sys.argv[2]; bad = []
def body(sig):
    if sig not in s: bad.append("missing: " + sig); return ""
    a = s.rindex(sig); return s[a:s.index("\n}\n", a)]
need = {
 "int32_t __fill_v4l2_buffer(struct t21_frame_buffer_abi *vb,": (
   "b->flags &= 0xffff1bb8;", "case 1:", "case 3:", "b->flags = flags | 0x2;", "case 5:", "flags |= 0x40;",
   "case 4:", "flags |= 0x4;", "return (int32_t)flags;", "return (int32_t)state;"),
 "int isp_vic_frd_show(struct seq_file *m, void *v)": (
   "for (i = 0; i < T21_VIC_ERR_LOG && (int32_t)i < (int32_t)err_all; i++)",),
 "int32_t tisp_dmsc_sp_d_sigma_3_np_cfg(void)\n{": (
   "uint32_t v = a[5] << 25 | a[4] << 20 | a[0] | a[3] << 15 | a[2] << 10;",
   "system_reg_write(0x10b4, v | a[1] << 5);",
   "system_reg_write(0x10b8, a[11] << 25 | a[10] << 20 | a[6] | a[9] << 15 | a[8] << 10 | a[7] << 5);",
   "system_reg_write(0x10bc, a[15] << 15 | a[14] << 10 | a[12] | a[13] << 5);"),
}
for sig, lines in need.items():
    b = body(sig)
    for l in lines:
        if b and l not in b: bad.append("%s: missing %r" % (sig.split('(')[0], l))
for f, l in (("__fill_v4l2_buffer.spec", ":0x48=0,1,2,3,4,5,6,7,"), ("tx_isp_module_init.spec", "PTRSYM tx_isp_notify")):
    try: t = open("%s/%s" % (hd, f)).read()
    except OSError: t = ""
    if l not in t: bad.append("%s: missing %r" % (f, l))
if bad: print("\n".join(bad)); sys.exit(1)
PY
}
guard "$SRC" "$HD" || { echo "t21_trd_539_check: FAIL"; exit 1; }
echo "t21_trd_539_check: source OK"
[ "$1" = --mutate ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; n=0; k=0
for m in 's/return (int32_t)state;/return 0;/' 's/(int32_t)i < (int32_t)err_all/i < err_all/' \
	's/flags |= 0x40;/flags |= 0x4;/' 's/a\[13\] << 5);/a[13] << 6);/' 's/v | a\[1\] << 5/v/'; do
	n=$((n + 1)); sed "$m" "$SRC" > "$T/src.c"
	if cmp -s "$SRC" "$T/src.c"; then echo "mutant $n did not apply: $m"; exit 1; fi
	if guard "$T/src.c" "$HD" > /dev/null; then echo "mutant $n survived: $m"; exit 1; fi
	k=$((k + 1))
done
mkdir "$T/hd"; sed 's/PTRSYM tx_isp_notify//' "$HD/tx_isp_module_init.spec" > "$T/hd/tx_isp_module_init.spec"; cp "$HD/__fill_v4l2_buffer.spec" "$T/hd/"
n=$((n + 1)); guard "$SRC" "$T/hd" > /dev/null && { echo "spec mutant survived"; exit 1; }; k=$((k + 1))
echo "t21_trd_539_check: $k/$n mutants killed"
