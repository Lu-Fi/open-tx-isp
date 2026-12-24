#!/bin/sh
# check_t31_adr_bank_2022.sh [--mutate] [driver/t31]   (Lu-Fi/openimp#2022)
# tiziano_adr_params_refresh must copy from the tuning bank what the stock function copies (43 memcpy from tparams,
# tests/t31_adr_params_vendor.txt; bank = tparams + 0x111c0).  Was: param_adr_para_array (bank + 0x1102c, 32 bytes)
# always came from the built-in copy.  Every stock (offset, size) pair must appear as
# "memcpy(<dst>, src + ADR_TBIN_OFF_x, <size>)" in ours, the first one with the stock destination name.  One more
# row is allowed: param_adr_centre_w_dis_array (bank + 0x114f0, 124 bytes; the stock fills it in its tool-control
# branch).  With T31_OEM_KO set the pinned list is compared with the ko (t31_ko_memcpy_list.py).
# --mutate: mutants must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
here=$(cd "$(dirname "$0")" && pwd)
n=check_t31_adr_bank_2022
t=$d/tx_isp_tuning.c; v=$here/t31_adr_params_vendor.txt
[ -f "$t" ] && [ -f "$v" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		[ -n "$m" ] || continue
		w=$(mktemp -d)
		sed "$m" "$t" > "$w/tx_isp_tuning.c"
		cmp -s "$t" "$w/tx_isp_tuning.c" && { echo "$n: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done <<'M'
/memcpy(param_adr_para_array, src + ADR_TBIN_OFF_PARA, 0x20);/d
s/^#define ADR_TBIN_OFF_PARA             0x1102c/#define ADR_TBIN_OFF_PARA             0x11030/
s/memcpy(param_adr_para_array, src + ADR_TBIN_OFF_PARA, 0x20);/memcpy(param_adr_para_array, src + ADR_TBIN_OFF_PARA, 0x1c);/
s/memcpy(param_adr_ctc_kneepoint_array, src + ADR_TBIN_OFF_CTC_KP, 0x44);/memcpy(param_adr_ctc_kneepoint_array, src + ADR_TBIN_OFF_MIN_KP, 0x44);/
M
	echo "$n: $k mutants caught"; exit 0
fi
w=$(mktemp -d) || exit 2
trap 'rm -rf "$w"' EXIT
grep -v '^#' "$v" > "$w/v"
ko=
if [ -n "$T31_OEM_KO" ] && [ -s "$T31_OEM_KO" ]; then
	python3 "$here/t31_ko_memcpy_list.py" "$T31_OEM_KO" tiziano_adr_params_refresh | cmp -s - "$w/v" ||
		{ echo "$n: tests/t31_adr_params_vendor.txt differs from $T31_OEM_KO"; exit 1; }
	ko=" (pinned list equals the ko)"
fi
python3 - "$t" "$w/v" "$n" <<'PY' || exit 1
import re, sys
t = open(sys.argv[1]).read(); n = sys.argv[3]
a = t.index('int tiziano_adr_params_refresh(void)\n{'); fn = t[a:t.index('\n}\n', a)]
defs = dict(re.findall(r'#define (ADR_TBIN_OFF_\w+)\s+(0x[0-9a-f]+)', t))
ours = [(int(defs[d], 16), int(sz, 0), dst) for dst, d, sz in re.findall(r'memcpy\((\w+), src \+ (ADR_TBIN_OFF_\w+), (\w+)\);', fn)]
vend = [(int(l.split()[1], 16) - 0x111c0, int(l.split()[2]), l.split()[0]) for l in open(sys.argv[2]) if l.strip()]
bad = 0
for o, s, name in vend:
    if (o, s) not in [(a, b) for a, b, _ in ours]:
        print('%s: FAIL stock copies %d bytes from bank + 0x%x into %s, ours does not' % (n, s, o, name)); bad = 1
if vend and (vend[0][0], vend[0][1], vend[0][2]) not in ours:
    print('%s: FAIL %s must be loaded from bank + 0x%x' % (n, vend[0][2], vend[0][0])); bad = 1
extra = sorted(set((a, b) for a, b, _ in ours) - set((a, b) for a, b, _ in vend))
if extra != [(0x114f0, 124)]:
    print('%s: FAIL bank copies the stock does not make: %s' % (n, ['0x%x/%d' % e for e in extra])); bad = 1
sys.exit(bad)
PY
echo "$n: OK$ko"
