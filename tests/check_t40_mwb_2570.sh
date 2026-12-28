#!/bin/sh
# check_t40_mwb_2570.sh [--mutate] [driver/t40]   (openimp #2570)
# T40 manual white balance: with the translated AWB chain live, SetAwbAttr goes through the stock tisp_s_awb_attr (mode and u16 gain
# pair into the AWB context, the AWB pass applies gain * 4 - 1024 + offset) and never writes the gain raw into 0x4004 / 0x5004; the
# stock modes 0..9 are accepted; the custom AWB library result does not write the registers raw either; GetAwbAttr reads the stored
# mode / gain pair / current gains from the context.  Source guard of the ioctl wrappers (static, no vendor counterpart);
# the getter itself runs in t40_awb_get_attr_2570_oracle.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=$(cd "${1:-$H/../driver/t40}" && pwd); f=$d/tx_isp_t40_recovered.c; n=check_t40_mwb_2570
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
check() { # file
	sed -n '/^static int regtrace_t40_tuning_set_awb_attr(/,/^}/p' "$1" > "$W/set.c"
	sed -n '/^static void regtrace_t40_awb_attr_snapshot(/,/^}/p' "$1" > "$W/snap.c"
	sed -n '/^int32_t tisp_awb_algo_handle(/,/^}/p' "$1" > "$W/algo.c"
	[ -s "$W/set.c" ] && [ -s "$W/snap.c" ] && [ -s "$W/algo.c" ] || { echo "$n: function not found"; return 1; }
	# setter: live branch ends in tisp_s_awb_attr(0, ...) and returns before any raw register apply
	awk '/if \(live\) \{/{l=1} l&&/tisp_s_awb_attr\(0, /{s=1} l&&/regtrace_awb_grayworld_apply/{bad=1} l&&/return 0;/{if(s&&!bad)ok=1; exit} END{exit !ok}' "$W/set.c" || { echo "$n: setter live branch"; return 1; }
	grep -q 'attr.mode > (live ? 9U : 1U)' "$W/set.c" || { echo "$n: live mode limit"; return 1; }
	grep -q 'WRITE_ONCE(regtrace_awb_control_mode, 0U);' "$W/set.c" || { echo "$n: AWB pass held"; return 1; }
	# getter: live values from the context, start gains = current gains
	grep -q 't40_awb_live_words(&lmode, lgain, lcur)' "$W/snap.c" || { echo "$n: getter live words"; return 1; }
	grep -q 'attr->start.rgain = lcur\[0\];' "$W/snap.c" || { echo "$n: getter start"; return 1; }
	grep -q 'lmode == 9U ? 0U : lmode' "$W/snap.c" || { echo "$n: getter mode 9"; return 1; }
	# custom library result: no raw register write while the chain is live
	grep -q '!READ_ONCE(t40_vawb_live) && rg && bg' "$W/algo.c" || { echo "$n: algo raw write"; return 1; }
}
check "$f" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$f" > "$W/m.c"; cmp -s "$f" "$W/m.c" && { echo "$n: mutation did not apply: $m"; exit 1; }
		check "$W/m.c" > "$W/mo" 2>&1 && { echo "$n: mutant not caught: $m"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/(void)tisp_s_awb_attr(0, (uintptr_t)&attr);/regtrace_awb_grayworld_apply(rgain, bgain);/
s/attr.mode > (live ? 9U : 1U)/attr.mode > 1U/
/^static int regtrace_t40_tuning_set_awb_attr(/,/^}/s/WRITE_ONCE(regtrace_awb_control_mode, 0U);/WRITE_ONCE(regtrace_awb_control_mode, 1U);/
s/attr->start.rgain = lcur\[0\];/attr->start.rgain = attr->gain.rgain;/
s/lmode == 9U ? 0U : lmode/lmode/
s/!READ_ONCE(t40_vawb_live) \&\& rg \&\& bg/rg \&\& bg/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
