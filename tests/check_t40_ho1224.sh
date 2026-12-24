#!/bin/sh
# check_t40_ho1224.sh   (openimp #1820)
# Hand oracles for T40 functions the 2026-12-24 re-validation could not prove automatically: video_input_cmd_open,
# __private_spin_lock_irqsave, __vb2_queue_cancel, ispvic_frame_channel_clearbuf, tisp_wdr_paixu_part_0,
# csi_core_ops_init and tx_vic_enable_irq (stock mode and our acknowledge-filter mode) against the stock tx-isp-t40.ko
# in Unicorn (tools/ko_emu/oracle_t40_ho1224.py): valid object graphs, callee log, objects, return value, and
# single-instruction mutants of our functions that must die.  Needs T40_OEM_KO and T40_RECOVERED_NOINL_O; without them
# the oracle is skipped (an error with T40_ORACLE_STRICT=1).  No temporary files.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_ho1224: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
want=8
out=$(python3 "$H/../tools/ko_emu/oracle_t40_ho1224.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" --mutants "${MUTANTS:-12}" 2>&1); rc=$?
echo "$out" | grep '^oracle_t40_ho1224 '
ok=$(echo "$out" | grep -c ' cases, 0 mismatches, 0 vendor stops; vendor insns run \([0-9]*\)/\1$')
[ $rc = 0 ] && [ "$ok" = $want ] || { echo "$out" | grep -v '^oracle_t40_ho1224 ' | tail -8; echo "check_t40_ho1224: oracle FAIL (rc $rc, $ok of $want functions equal with full stock coverage)"; exit 1; }
k=0; t=0; n=0
for l in $(echo "$out" | sed -n 's/.*: mutants \([0-9]*\) of \([0-9]*\) killed; alive: -$/\1:\2/p'); do
	[ "${l%:*}" -gt 0 ] || { echo "check_t40_ho1224: a function without a killed mutant"; exit 1; }
	k=$((k + ${l%:*})); t=$((t + ${l#*:})); n=$((n + 1))
done
[ $n = $want ] || { echo "check_t40_ho1224: only $n of $want functions have all their mutants killed"; exit 1; }
echo "check_t40_ho1224: oracle ok (stock == ours, $want functions)"
echo "check_t40_ho1224: $k/$t instruction mutations killed"
