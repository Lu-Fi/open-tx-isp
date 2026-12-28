#!/bin/sh
# check_t23_sharpness_2109.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2109, B2-08)
# T23 user sharpness like stock tisp_dmsc_sharpness_set (tx-isp-t23.ko 0x54c44): the five 9-point strength curves are
# scaled from the active tuning bank and the block is refreshed once at the latched gain.  The old code patched three
# registers after every gain step (two latches per step) and a day/night refresh wrote the unscaled values back.
# Host model against the stock formula (also with a bank value above the 600 / 800 target), source guard on the gain step.
# Oracle: tools/ko_emu/hand_t23/tisp_dmsc_sharpness_set.spec, 1000 cases, with T23_OEM_KO + T23_CORE_O.
N=check_t23_sharpness_2109
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); C=${1:-$H/../driver/t23}/tx_isp_t23_core.c
[ -r "$C" ] || { echo "$N: driver/t23 not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v f="$2" 'index($0, f) == 1 && !p {b=""; q=1} q{b=b $0 "\n"} q&&/;$/{q=0} q&&/^{$/{p=1; q=0; printf "%s", b; next} p{print} p&&/^}/{exit}' "$1"; }
run() {
	body "$1" 'static int regtrace_t23_source_apply_total_gain_value(' > "$W/b"
	[ -s "$W/b" ] || { echo "gain step not found"; return 3; }
	grep -q 'tisp_dmsc_sharpness_set(' "$W/b" && { echo "a gain step patches the sharpness registers again"; return 1; }
	body "$1" 'int32_t tiziano_dmsc_params_refresh(void)' | tr -s ' \n' ' ' |
		grep -q 'if (regtrace_t23_source_dmsc_sharpness != 0x80U) tisp_dmsc_sharpness_set(regtrace_t23_source_dmsc_sharpness, 0); return 0;' ||
		{ echo "a new bank does not get the user sharpness"; return 1; }
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define T23_TPARAMS_ACTIVE_OFFSET 64
#define REGTRACE_T23_DMSC_TUNING_OFFSET 160
#define T23_IQ_HEADER_SIZE 32
static unsigned char tparams[0x1000] __attribute__((aligned(8)));
#define CV(n) static unsigned char n[36] __attribute__((aligned(4)))
CV(dmsc_sp_d_w_sp_stren_array); CV(dmsc_sp_d_b_sp_stren_array); CV(dmsc_sp_ud_w_sp_stren_array); CV(dmsc_sp_ud_b_sp_stren_array); CV(dmsc_uu_stren_array);
static uint32_t regtrace_t23_dmsc_gain_old = 0x23456, regtrace_t23_source_dmsc_sharpness = 0x80, calls, at;
static int32_t tisp_dmsc_all_reg_refresh(int32_t g) { calls++; at = g; return 0; }
EOF
	body "$1" 'int tisp_dmsc_sharpness_set(uint32_t obj, uint32_t val)'
	cat <<'EOF'
#define CK(c, m) do { if (!(c)) { printf("%s (sharpness %u, entry %u)\n", m, s, i); return 1; } } while (0)
static uint32_t want(uint32_t s, uint32_t v, uint32_t top) { return s < 129 ? (s * v) >> 7 : (((top - v) * (s - 128)) >> 7) + v; }
int main(void)
{
	static const struct { unsigned char *c; uint32_t off, top; } t[5] = { { dmsc_sp_d_w_sp_stren_array, 0x530, 600 }, { dmsc_sp_d_b_sp_stren_array, 0x554, 600 },
		{ dmsc_sp_ud_w_sp_stren_array, 0x708, 600 }, { dmsc_sp_ud_b_sp_stren_array, 0x72c, 600 }, { dmsc_uu_stren_array, 0x20c, 800 } };
	uint32_t s = 0, i = 0, c, k, v, o;
	for (k = 0; k < sizeof(tparams) / 4; k++) { v = (k * 2654435761u) >> 22; memcpy(tparams + 4 * k, &v, 4); }
	for (s = 0; s < 256; s++) {
		calls = 0; CK(tisp_dmsc_sharpness_set(s | 0x100, 7) == 0, "result"); CK(calls == 1 && at == 0x23456, "one refresh at the latched gain");
		CK(regtrace_t23_source_dmsc_sharpness == s, "stored value");
		for (c = 0; c < 5; c++) for (i = 0; i < 9; i++) {
			memcpy(&v, tparams + 192 + t[c].off + 4 * i, 4); memcpy(&o, t[c].c + 4 * i, 4); CK(o == want(s, v, t[c].top), "curve value");
			if (s == 128) CK(o == v, "128 is the bank");
		}
	}
	return 0;
}
EOF
	} > "$W/m.c"
	"$CC" -w -O1 -o "$W/m" "$W/m.c" 2> "$W/cc.log" || { head -3 "$W/cc.log"; return 3; }
	timeout 20 "$W/m"
}
if [ $mut -eq 1 ]; then
	run "$C" > /dev/null || { echo "$N: base already fails"; exit 1; }
	k=0; n=0
	while IFS='|' read -r what m; do
		n=$((n + 1)); sed "$m" "$C" > "$W/c.c"; cmp -s "$C" "$W/c.c" && { echo "$N: mutation $what does not apply"; exit 1; }
		run "$W/c.c" > /dev/null; [ $? = 1 ] && k=$((k + 1)) || echo "$N: mutation $what survived"
	done <<'MUT'
gainstep|/^static int regtrace_t23_source_apply_total_gain_value/,/^}/s/^    tparams\[0x3934\] = .*$/&\n    tisp_dmsc_sharpness_set(regtrace_t23_source_dmsc_sharpness, 0);/
newbank|/^int32_t tiziano_dmsc_params_refresh/,/^}/s/^        tisp_dmsc_sharpness_set.*$/        ;/
target|s/dmsc_uu_stren_array, 0x20c, 800 }/dmsc_uu_stren_array, 0x20c, 600 }/
offset|s/dmsc_sp_ud_b_sp_stren_array, 0x72c, 600 }/dmsc_sp_ud_b_sp_stren_array, 0x708, 600 }/
shift|/^int tisp_dmsc_sharpness_set/,/^}/s/(sharpness \* in\[i\]) >> 7/(sharpness * in[i]) >> 8/
signed|/^int tisp_dmsc_sharpness_set/,/^}/s/(((curves\[c\].top - in\[i\]) \* (sharpness - 0x80U)) >> 7)/((int32_t)((curves[c].top - in[i]) * (sharpness - 0x80U)) >> 7)/
last|/^int tisp_dmsc_sharpness_set/,/^}/s/i < 9;/i < 8;/
norefresh|/^int tisp_dmsc_sharpness_set/,/^}/s/return tisp_dmsc_all_reg_refresh(regtrace_t23_dmsc_gain_old);/return 0;/
store|/^int tisp_dmsc_sharpness_set/,/^}/s/^    regtrace_t23_source_dmsc_sharpness = sharpness;$//
MUT
	[ $k = $n ] || { echo "$N --mutate: FAILED ($k of $n)"; exit 1; }
	echo "$N --mutate: $k/$n source mutations killed"; exit 0
fi
run "$C" || { echo "$N: FAIL"; exit 1; }
echo "$N: OK"
if [ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_CORE_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T23_OEM_KO" "$T23_CORE_O" "$H/../tools/ko_emu/hand_t23/tisp_dmsc_sharpness_set.spec" --n 1000 2>&1)
	case "$out" in *"tisp_dmsc_sharpness_set: 1000 cases, 0 mismatches"*) echo "$N: oracle ok (stock == ours)" ;; *) echo "$out" | tail -4 | cut -c1-300; echo "$N: oracle FAIL"; exit 1 ;; esac
else
	echo "$N: oracle SKIP (T23_OEM_KO / T23_CORE_O / python3 unicorn+pyelftools)"
	[ -z "${T23_ORACLE_STRICT:-}" ] || exit 1
fi
