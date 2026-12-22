#!/bin/sh
# check_t40_ae_par_calc_1698.sh [--mutate]   (openimp #1698, #539)
# T40 tisp_ae_par_calc is readable C rebuilt from the stock tx-isp-t40.ko (0x21a38).  The lift had lost a delay
# slot (seb v1,v0 at 0x21c4c) and a movn, so it stored the loop end pointer cache+964 in aeShowPar[ch]+532 instead
# of the EV-list length (index of the first entry that equals its successor, else 15).
# Source guard on driver/t40/tx_isp_t40_recovered.c (stock facts), --mutate: every source mutant must fail.
# Behaviour proof: tools/ko_emu/oracle_t40_ae_par_calc_1698.py (Unicorn, stock instructions vs our object: helper
# calls with arguments, every byte of the AE cache / show block) when T40_OEM_KO and T40_RECOVERED_O are set.
# No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_ae_par_calc_1698: $f not readable"; exit 1; }
src() {
	body=$(awk '/^int64_t tisp_ae_par_calc\(uint32_t a0, uintptr_t a1\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_ae_par_calc_1698: tisp_ae_par_calc not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_ae_par_calc_1698: $what"; r=1; }
	done <<'LIST'
1@EV-list length is not stored at aeShowPar +532@show[133] = i;							/* +532 */
1@EV-list search does not stop at the first repeated entry@if (ev[i] == ev[i + 1])
1@EV-list search does not cover entries 0..14@for (i = 0; i < T40_AE_PC_ROWS - 1; i++) {
1@frame-rate word is not stored at aeShowPar +512@show[128] = fix_point_div_32(shift, one_s,
1@EV is not mult3(shift, time << shift, gain, gain)@ev[n] = fix_point_mult3_32(shift, row[0] << (shift & 31), row[1], row[2]);
1@row time is not limited to the frame-rate maximum@row[0] = it_fps < it ? it_fps : it;
1@clamping is not skipped for control word +8@if (*(const uint16_t *)(ctl + 8) != 0)
1@integration-time clamp is not skipped for control word +6@if (*(const uint16_t *)(ctl + 6) == 0) {
LIST
	[ "$(printf '%s\n' "$body" | grep -c 'goto \|local_[0-9a-f]')" = 0 ] || { echo "check_t40_ae_par_calc_1698: lifted goto / local_ is back"; r=1; }
	return $r
}
src < "$f" || exit 1
echo "check_t40_ae_par_calc_1698: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_ae_par_calc_1698: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_ae_par_calc_1698: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/show\[133\] = i;/show[133] = (uint32_t)(uintptr_t)(cache + 241);/
s/if (ev\[i\] == ev\[i + 1\])/if (ev[i] != ev[i + 1])/
s/for (i = 0; i < T40_AE_PC_ROWS - 1; i++) {/for (i = 0; i < T40_AE_PC_ROWS; i++) {/
s/row\[0\] = it_fps < it ? it_fps : it;/row[0] = it;/
s/if (\*(const uint16_t \*)(ctl + 6) == 0) {/if (*(const uint16_t *)(ctl + 8) == 0) {/
MUT
	echo "check_t40_ae_par_calc_1698: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	[ -z "${T40_ORACLE_STRICT:-}" ] || { echo "check_t40_ae_par_calc_1698: oracle inputs missing (strict)"; exit 1; }
	echo "check_t40_ae_par_calc_1698: oracle SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_ae_par_calc_1698.py" "$T40_OEM_KO" "$T40_RECOVERED_O" --n "${N:-600}" 2>&1 | grep '^oracle_t40_ae_par_calc_1698:')
case "$out" in *" 0 mismatches "*"never run: -"*) ;; *) echo "$out"; echo "check_t40_ae_par_calc_1698: oracle FAIL"; exit 1;; esac
echo "check_t40_ae_par_calc_1698: oracle ok (stock == ours, all stock instructions run)"
