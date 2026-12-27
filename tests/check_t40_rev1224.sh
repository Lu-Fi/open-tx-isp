#!/bin/sh
# check_t40_rev1224.sh   (openimp #2115, #2116, #2118, #2119, #2122, #2123 ...)
# T40 fixes of the 2026-12-24 driver review, each against the stock tx-isp-t40.ko in Unicorn
# (tools/ko_emu/oracle_t40_rev1224.py on the harness of oracle_t40_ho1224.py).  Equal means: stop reason, return value,
# callee log, objects; every stock instruction run; single-instruction mutants of our functions must all die.
# Source guard first (works without the stock module).  Needs T40_OEM_KO and T40_RECOVERED_NOINL_O for the oracle;
# without them it is skipped (an error with T40_ORACLE_STRICT=1).  No temporary files.
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c; n=check_t40_rev1224
[ -r "$f" ] || { echo "$n: $f not readable"; exit 1; }
r=0
while IFS='@' read -r cnt what pat; do
	[ "$(grep -cF -- "$pat" "$f")" = "$cnt" ] || { echo "$n: $what"; r=1; }
done <<'LIST'
1@settle_time_cal lost the stock window 300..399 -> 8 (#2115)@    T40_SETTLE_WIN(300U, 100U, 8);
1@settle_time_cal lost the stock window 400..499 -> 11 (#2115)@    T40_SETTLE_WIN(400U, 100U, 11);
1@the default MSCA programming does not take the post-scale crop from the channel state (#2116)@    t40_msca_crop_words(q, ch, pos, size);
3@a default MSCA pass writes the post-scale crop position as 0 (#2116)@base + 0x28, crop_pos
1@the shadow MSCA pass writes the post-scale crop position as 0 (#2116)@regtrace_t40_msca_shadow_pair(crop_pos, base + 0x28, &pairs);
1@tisp_ae_api_get_exp_list reads the ladder at &ctx[87] instead of through the pointer (#2118)@    uint32_t *ladder = (uint32_t *)(uintptr_t)ctx[87];
1@a later open of /dev/tx-isp wipes the shared context again (#2119)@    if (atomic_inc_return(&regtrace_tx_isp_open_count) == 1)
1@REQBUFS on a streaming frame channel frees the buffer structs under the stream (#2122)@    if (t40_framechan_reqbufs_busy(ctx)) {
1@STREAMOFF on an idle frame channel runs the whole stop (#2122)@    if (!enable && t40_framechan_streamoff_idle(ctx))
1@fewer buffers tracked than REQBUFS accepts (#2122)@#define REGTRACE_FRAMECHAN_QBUF_SHADOW_MAX 64
1@the done ring holds fewer entries than there are buffers (#2122)@#define REGTRACE_IRQ_FRAME_DONE_QUEUE_MAX REGTRACE_FRAMECHAN_REPAIRED_BUFFER_MAX
1@poll() on a frame channel answers never ready (#2122)@    return POLLIN | POLLOUT | POLLRDNORM | POLLWRNORM;
1@vin_s_stream reads the stream mode past the sensor attribute (+0x4f0, stock +0x13c) (#2123)@    uint8_t reserved_000[0x13c];
1@vin_s_stream takes the video ops from ops + 0x10 (stock ops + 4) (#2123)@    struct t40_vin_stream_video_ops *video;     /* +0x04
LIST
[ $r = 0 ] || exit 1
echo "$n: source ok"
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
want=$(python3 -c 'import sys; sys.path.insert(0, sys.argv[1]); import oracle_t40_rev1224 as R; print(len(R.MINE.split(",")))' "$H/../tools/ko_emu")
out=$(python3 "$H/../tools/ko_emu/oracle_t40_rev1224.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" --mutants "${MUTANTS:-12}" 2>&1); rc=$?
echo "$out" | grep '^oracle_t40_ho1224 '
# Tzn_Msca_cfg_load ends with a tail call (stock +0x808 jr.hb t9 to system_reg_write, +0x80c its delay slot): the
# code hook does not report that jump, the call itself is in the compared callee log (the last write, 0x16010 = 1)
ok=$(echo "$out" | grep -c -e ' cases, 0 mismatches, 0 vendor stops; vendor insns run \([0-9]*\)/\1$' \
	-e 'cfgload/Tzn_Msca_cfg_load: [0-9]* cases, 0 mismatches, 0 vendor stops; vendor insns run 630/632; never run 2 in +808..+80c$')
[ $rc = 0 ] && [ "$ok" = "$want" ] || { echo "$out" | grep -v '^oracle_t40_ho1224 ' | tail -8; echo "$n: oracle FAIL (rc $rc, $ok of $want functions equal with full stock coverage)"; exit 1; }
k=0; t=0; c=0
# H.mutants line: "mutants K of N killed (hung H[: offsets], capped C[: offsets]); alive: -" (#2207); more than 25 % hung + capped fails here too
for l in $(echo "$out" | sed -n 's/.*: mutants \([0-9]*\) of \([0-9]*\) killed (hung \([0-9]*\)[^,]*, capped \([0-9]*\)[^)]*); alive: -$/\1:\2:\3:\4/p'); do
	lk=${l%%:*}; r=${l#*:}; lt=${r%%:*}; r=${r#*:}; lh=$((${r%%:*} + ${r#*:}))   # runaways = hung + capped (#2207 D7)
	[ "$lk" -gt 0 ] || { echo "$n: a function without a killed mutant"; exit 1; }
	[ $((lh * 4)) -le "$lt" ] || { echo "$n: more than 25 % of the mutants of a function ran away (hung + capped $lh of $lt)"; exit 1; }
	k=$((k + lk)); t=$((t + lt)); c=$((c + 1))
done
[ "$c" = "$want" ] || { echo "$n: only $c of $want functions have all their mutants killed"; exit 1; }
echo "$n: oracle ok (stock == ours, $want functions)"
# our own functions without a stock counterpart: model of the stock flow (tools/ko_emu/model_t40_rev1224.py)
mo=$(python3 "$H/../tools/ko_emu/model_t40_rev1224.py" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" --mutants "${MUTANTS:-12}" 2>&1); mrc=$?
echo "$mo" | grep '^model_t40_rev1224 '
wm=$(python3 -c 'import sys; sys.path.insert(0, sys.argv[1]); import model_t40_rev1224 as M; print(len(M.MINE.split(",")))' "$H/../tools/ko_emu")
okm=$(echo "$mo" | grep -c ': mutants [1-9][0-9]* of [0-9]* killed; alive: -$')
[ $mrc = 0 ] && [ "$okm" = "$wm" ] || { echo "$mo" | tail -5; echo "$n: model FAIL (rc $mrc, $okm of $wm rows with all mutants killed)"; exit 1; }
mk=$(echo "$mo" | sed -n 's/.*: mutants \([0-9]*\) of \([0-9]*\) killed.*/\1 \2/p' | awk '{k += $1; t += $2} END {print k + 0, t + 0}')
k=$((k + ${mk% *})); t=$((t + ${mk#* }))
echo "$n: $k/$t instruction mutations killed"
