#!/bin/sh
# openimp #1323 (T41, vendor-equal): the HV flip control (0x08000073) skips tisp_lsc_hvflip when the cached
# orientation equals the request.  Stock keeps that cache in the tuning channel word +20 (libt41-firmware 1.2.5
# tx_isp_core_ops_s_ctrl 0x8afc lw v0,20(ch) / 0x8b00 beq -> skip) and isp_core_tunning_open clears it on every
# enable (0x6e68 sw zero,20(s0)); tisp_init reloads the LSC mesh unflipped at every session.  Ours caches in
# t41_lsc_flip_mode, which the open never reset, so the same flip after a streamer restart left the
# LSC mesh unflipped (#1317 class on T41). Fix: use the stock word +20 as the cache.
# usage: check_t41_lsc_flip_open_1323.sh [--mutate] <driver/t41 dir>
MUT=0; [ "$1" = --mutate ] && { MUT=1; shift; }
D=${1:-../driver/t41}; F=$D/tx_isp_t41_recovered.c
chk() {
  python3 -I - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
def body(name):
    m = re.search(r'\n[a-z_0-9 *]*\b' + name + r'\([^;{]*\)\s*\{(.*?)\n\}', s, re.S)
    return m.group(1) if m else ''
op = body('isp_core_tunning_open'); hv = body('t41_tuning_hvflip')
c = [
 ('open clears tuning word +20 in the enable branch before tisp_enable_tuning',
  re.search(r'T41_TUNING_OPEN_ENABLE\) \{[^}]*\(tun \+ 20\) = 0;\s*if \(tisp_enable_tuning\(\)', op, re.S)),
 ('flip control reads the tuning pointer', re.search(r'\n\s*tun = \*\(char \*\*\)\(core_sd \+ 560\);\n', hv)),
 ('LSC skip compares tuning word +20 (stock 0x8afc)',
  re.search(r'if \(t41_kernel_data_ptr\(tun\) \? \*\(uint32_t \*\)\(void \*\)\(tun \+ 20\) != attr\[0\] : t41_lsc_flip_mode != \(int\)attr\[0\]\) \{\s*t41_hvflip_lsc_args', hv)),
 ('LSC apply stores the mode in word +20 (stock 0x8b6c)',
  re.search(r'tisp_lsc_hvflip\([^;]*;\s*t41_lsc_flip_mode = attr\[0\];\s*if \(t41_kernel_data_ptr\(tun\)\) \*\(uint32_t \*\)\(void \*\)\(tun \+ 20\) = attr\[0\];\s*\}', hv)),
]
bad = [n for n, ok in c if not ok]
for n in bad: print('t41_lsc_flip_open_1323: FAIL', n)
sys.exit(1 if bad else 0)
PY
}
chk "$F" || exit 1
if [ $MUT = 1 ]; then
  for m in 's/(tun + 20) = 0;$/(tun + 24) = 0;/' 's/ \*(uint32_t \*)(void \*)(tun + 20) != attr\[0\] :/ 1 ? t41_lsc_flip_mode != (int)attr[0] :/' 's/(tun)) \*(uint32_t \*)(void \*)(tun + 20) = attr\[0\];/(tun)) (void)0;/'; do
    T=$(mktemp); sed "$m" "$F" > "$T"
    if cmp -s "$T" "$F"; then echo "t41_lsc_flip_open_1323: mutation did not apply: $m"; rm -f "$T"; exit 1; fi
    if chk "$T" >/dev/null; then echo "t41_lsc_flip_open_1323: mutation NOT caught: $m"; rm -f "$T"; exit 1; fi
    rm -f "$T"
  done
fi
echo "t41_lsc_flip_open_1323: ok"
