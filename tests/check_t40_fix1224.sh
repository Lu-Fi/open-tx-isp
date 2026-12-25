#!/bin/sh
# check_t40_fix1224.sh   (openimp #1914, #1915, #1916, #1917, #1905)
# T40 fixes found by the hand oracles of the 2026-12-24 re-validation, each against the stock tx-isp-t40.ko in Unicorn
# (tools/ko_emu/oracle_t40_fix1224.py on the harness of oracle_t40_ho1224.py): __vb2_queue_free, frame_channel_release, csi_video_s_stream,
# isp_core_tuning_init, tx_isp_csi_probe, Tzn_Msca_Shd_mask, Tzn_Msca_Shd_line_chx, and the #1905 rows
# tisp_gsm_main_init, tisp_gsm_{main,sec}_long_process_api, tisp_wdr_get_lum_s.  Equal means: stop reason, return value,
# callee log with rendered log lines, objects; every stock instruction run; single-instruction mutants of our functions
# must die.  The one documented difference (busy return of the two Shd writers releases the state lock) is part of the
# expectation, see the oracle header.  Source guard first (works without the stock module).  Needs T40_OEM_KO and
# T40_RECOVERED_NOINL_O for the oracle; without them it is skipped (an error with T40_ORACLE_STRICT=1).  No temporary files.
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c; n=check_t40_fix1224
[ -r "$f" ] || { echo "$n: $f not readable"; exit 1; }
r=0
while IFS='@' read -r cnt what pat; do
	[ "$(grep -cF -- "$pat" "$f")" = "$cnt" ] || { echo "$n: $what"; r=1; }
done <<'LIST'
1@__vb2_queue_free does not free the buffer struct (#1914)@            private_kfree(queue->bufs[i]);
1@__vb2_queue_free frees a buffer the live REQBUFS owner still holds (#1914)@        if (!regtrace_framechan_owns_buf(queue->bufs[i]))
1@the owner test does not look at the live owner table (#1914)@            if (regtrace_framechan_repaired_buf[ch][i] == buf)
2@frame_channel_open / frame_channel_release do not free the queue at its base (#1914, #1758)@    __vb2_queue_free(channel->vb2_queue, channel->buffer_count);
1@__vb2_queue_free does not subtract the release count (#1914)@    queue->num_buffers -= (uint32_t)release_count;    /* stock 0xdd34: subu a1,a1,s4 */
0@frame_channel_release frees the queue at +176 (#1758)@__vb2_queue_free(channel->vb2_queue + 132
0@frame_channel_reqbufs calls __vb2_queue_free with one argument (#1914)@(uintptr_t (*)(uintptr_t))(uintptr_t)__vb2_queue_free)(s4);
1@csi_video_s_stream does not read the bus type through the attribute pointer (#1915)@    if (*(int32_t *)((char *)T40_CSI_CH_ATTR(sd, channel) + REGTRACE_CSI_CH_ACTIVE_OFFSET) != 1)
1@Tzn_Msca_Shd_Sta does not return the busy bit (#1916)@    return system_reg_read(MSCA_SHADOW_STATUS_REG) & 0x100;
3@a busy return of a Shd writer keeps the state lock (#1916, #1782)@SHD dma is busy, write reg value is err\n"
1@Shd mask busy return keeps the lock (#1916)@        private_spin_unlock_irqrestore((uintptr_t)state + 0x740, (uintptr_t)flags);   /* #1916: the OEM keeps the lock (0x6ca84) */
1@Shd line busy return keeps the lock (#1916)@        private_spin_unlock_irqrestore((uintptr_t)msca_state + 0x740, (uintptr_t)irq_flags);   /* #1916: the OEM keeps the lock (0x6d090) */
1@tuning mutex name is not the stock one (#1917)@"&tuning->mlock"
1@csi mutex name is not the stock one (#1917)@"&csd->mlock"
LIST
[ $r = 0 ] || exit 1
echo "$n: source ok"
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
want=11
out=$(python3 "$H/../tools/ko_emu/oracle_t40_fix1224.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-200}" --mutants "${MUTANTS:-6}" 2>&1); rc=$?
echo "$out" | grep '^oracle_t40_ho1224 '
ok=$(echo "$out" | grep -c ' cases, 0 mismatches, 0 vendor stops; vendor insns run \([0-9]*\)/\1$')
[ $rc = 0 ] && [ "$ok" = $want ] || { echo "$out" | grep -v '^oracle_t40_ho1224 ' | tail -8; echo "$n: oracle FAIL (rc $rc, $ok of $want functions equal with full stock coverage)"; exit 1; }
k=0; t=0; c=0
# H.mutants line: "mutants K of N killed (hung H[: offsets], capped C[: offsets]); alive: -" (#2207); more than 25 % hung + capped fails here too
for l in $(echo "$out" | sed -n 's/.*: mutants \([0-9]*\) of \([0-9]*\) killed (hung \([0-9]*\)[^,]*, capped \([0-9]*\)[^)]*); alive: -$/\1:\2:\3:\4/p'); do
	lk=${l%%:*}; r=${l#*:}; lt=${r%%:*}; r=${r#*:}; lh=$((${r%%:*} + ${r#*:}))   # runaways = hung + capped (#2207 D7)
	[ "$lk" -gt 0 ] || { echo "$n: a function without a killed mutant"; exit 1; }
	[ $((lh * 4)) -le "$lt" ] || { echo "$n: more than 25 % of the mutants of a function ran away (hung + capped $lh of $lt)"; exit 1; }
	k=$((k + lk)); t=$((t + lt)); c=$((c + 1))
done
[ $c = $want ] || { echo "$n: only $c of $want functions have all their mutants killed"; exit 1; }
echo "$n: oracle ok (stock == ours, $want functions)"
echo "$n: $k/$t instruction mutations killed"
