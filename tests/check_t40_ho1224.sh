#!/bin/sh
# check_t40_ho1224.sh   (openimp #1820)
# Hand oracles for T40 functions the 2026-12-24 re-validation could not prove automatically: video_input_cmd_open,
# __private_spin_lock_irqsave, __vb2_queue_cancel, ispvic_frame_channel_clearbuf, tisp_wdr_paixu_part_0,
# csi_core_ops_init and tx_vic_enable_irq (stock mode and our acknowledge-filter mode) against the stock tx-isp-t40.ko
# in Unicorn (tools/ko_emu/oracle_t40_ho1224.py): valid object graphs, callee log, objects, return value, and
# single-instruction mutants of our functions that must die.  tisp_af_set_weight is compared for sensor 0 only (ours serves
# no second sensor, #1929): informational, no row in hand_oracle_allow.tsv until sensor 1 is covered.  Our own regtrace_core_irq_oem_enable and t40_af_hw_wr
# (no stock counterpart) run against a model of what they have to do, with the same mutants.  Needs T40_OEM_KO and T40_RECOVERED_NOINL_O; without them
# the oracle is skipped (an error with T40_ORACLE_STRICT=1).  No temporary files.  A mutant that runs longer than
# MUT_TIMEOUT (60 s) is killed and listed as hung (counted as killed; more than 25 % hung fails), the whole oracle is
# limited to HO_TIMEOUT (7200 s), and a 'b .' selftest mutant must be reported hung.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_ho1224: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
want=8; wantm=2; wantk=10     # stock-equal entries, model entries, entries with mutants
sel=$(timeout -k 10 120 python3 "$H/../tools/ko_emu/oracle_t40_ho1224.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --selftest-hang 2>&1); rc=$?
echo "$sel" | grep '^oracle_t40_ho1224 selftest'
[ $rc = 0 ] && echo "$sel" | grep -q "^oracle_t40_ho1224 selftest: 'b .' mutant in .* reported hung" &&
	echo "$sel" | grep -q "^oracle_t40_ho1224 selftest: callee log cap reached .*counts equal" || { echo "$sel" | tail -4; echo "check_t40_ho1224: hang selftest FAIL (rc $rc)"; exit 1; }
out=$(timeout -k 30 "${HO_TIMEOUT:-7200}" python3 "$H/../tools/ko_emu/oracle_t40_ho1224.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" --mutants "${MUTANTS:-12}" 2>&1); rc=$?
[ $rc != 124 ] && [ $rc != 137 ] || { echo "check_t40_ho1224: oracle FAIL (longer than HO_TIMEOUT=${HO_TIMEOUT:-7200} s)"; exit 1; }
echo "$out" | grep '^oracle_t40_ho1224 '
ok=$(echo "$out" | grep -c ' cases, 0 mismatches, 0 vendor stops; vendor insns run \([0-9]*\)/\1$')
okm=$(echo "$out" | grep -c ' cases, 0 mismatches; model of our own function')
# tisp_af_set_weight: equal for sensor 0; the 4 stock instructions that select the sensor-1 context are not run (#1929)
okp=$(echo "$out" | grep -cF 'tisp_af_set_weight: 100 cases, 0 mismatches, 0 vendor stops; vendor insns run 98/102; never run 4 in +4c..+58 (declared: sensor 0 only, openimp #1929)')
[ "${N:-400}" != 400 ] || [ "$okp" = 1 ] || { echo "check_t40_ho1224: tisp_af_set_weight not equal for sensor 0 with 98/102 stock instructions"; exit 1; }
[ $rc = 0 ] && [ "$ok" = $want ] && [ "$okm" = $wantm ] || { echo "$out" | grep -v '^oracle_t40_ho1224 ' | tail -8; echo "check_t40_ho1224: oracle FAIL (rc $rc, $ok of $want functions equal with full stock coverage)"; exit 1; }
k=0; t=0; n=0; h=0
for l in $(echo "$out" | sed -n 's/.*: mutants \([0-9]*\) of \([0-9]*\) killed (hung \([0-9]*\)[^)]*); alive: -$/\1:\2:\3/p'); do
	lk=${l%%:*}; lh=${l##*:}; lt=${l#*:}; lt=${lt%:*}
	[ "$lk" -gt 0 ] || { echo "check_t40_ho1224: a function without a killed mutant"; exit 1; }
	[ $((lh * 4)) -le "$lt" ] || { echo "check_t40_ho1224: more than 25 % of the mutants of a function hung ($lh of $lt)"; exit 1; }
	k=$((k + lk)); t=$((t + lt)); h=$((h + lh)); n=$((n + 1))
done
[ $n = $wantk ] || { echo "check_t40_ho1224: only $n of $wantk functions have all their mutants killed"; exit 1; }
echo "check_t40_ho1224: oracle ok (stock == ours in $want entries and tisp_af_set_weight for sensor 0, model == ours in $wantm)"
echo "check_t40_ho1224: $k/$t instruction mutations killed (hung $h)"
