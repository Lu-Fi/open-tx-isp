#!/bin/sh
# check_ho1224_t41.sh [--mutate]   (Lu-Fi/openimp#1820, hand oracles 2026-12-24)
# T41 functions of driver/t41/tx_isp_t41_recovered.c the automatic binary oracle cannot generate a spec for (UNGEN:
# ours calls helpers the stock module does not have): fs_resume_module, tisp_tmo_deinit.
# The stock tx-isp-t41.ko function and our object (built here without inlining with the kernel recipe,
# tests/ho1224_kobj.sh) run in Unicorn on random and edge states: tools/ko_emu/oracle_ho1224_t41.py (what is compared,
# and which calls are ours only: its header).
# --mutate: the unchanged tree must pass first; then every source mutation is BUILT and must make the oracle of its
# function report mismatches (a mutant that does not apply, does not build or stops the oracle is a failure).
# Inputs: T41_OEM_KO, the compile recipe (HO_KCC, else T41_KCC, else t41.cc next to T31_KCC), python3 with
# unicorn + pyelftools; without them SKIP.
N=check_ho1224_t41
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); PY=$R/tools/ko_emu/oracle_ho1224_t41.py
KO=${T41_OEM_KO:-}; U=tx_isp_t41_recovered
kcc=${HO_KCC:-${T41_KCC:-}}; [ -n "$kcc" ] || { [ -n "${T31_KCC:-}" ] && kcc=$(dirname "$T31_KCC")/t41.cc; }
if [ ! -r "$KO" ] || [ ! -r "$kcc" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T41_OEM_KO / compile recipe t41.cc / python3 unicorn+pyelftools missing)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
NOINL="-fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref"
build() {	# build <tree> <out.o>
	bash "$H/ho1224_kobj.sh" t41 $U "$2" "$1" $NOINL || { echo "$N: build of $U failed"; tail -5 "$2.log"; return 1; }
}
echo "$N: vendor ko md5 $(md5sum "$KO" | cut -c1-8)"
build "$R" "$W/base.o" || exit 1
for p in fsresume tmodeinit; do
	python3 "$PY" $p "$KO" "$W/base.o" --n ${N_T41:-3000} > "$W/$p.log" 2>&1 || { tail -12 "$W/$p.log"; echo "$N: FAILED ($p differs from the vendor)"; exit 1; }
	tail -2 "$W/$p.log"
done
[ "$(cat "$W"/fsresume.log "$W"/tmodeinit.log | grep -c ': 0 mismatches in [1-9]')" = 2 ] || { echo "$N: FAILED (not both functions ran)"; exit 1; }
echo "$N: ok (2 functions equal to the vendor)"
[ $mut = 1 ] || exit 0
k=0; n=0; bad=0; j=0; J=${HO_JOBS:-4}
mtree() {	# a copy of the tree: driver/t41 real files, everything else links
	rm -rf "$M/m"; mkdir -p "$M/m/driver/t41"
	for e in "$R"/*; do [ "$(basename "$e")" = driver ] || ln -s "$e" "$M/m/"; done
	for e in "$R"/driver/*; do [ "$(basename "$e")" = t41 ] || ln -s "$e" "$M/m/driver/"; done
	cp -a "$R/driver/t41/." "$M/m/driver/t41/"
}
mutant1() {	# mutant <part> <function> <label> <sed script>
	mtree
	sed -i "$4" "$M/m/driver/t41/$U.c"
	if cmp -s "$M/m/driver/t41/$U.c" "$R/driver/t41/$U.c"; then echo "$N: mutation $3 did not change $U.c"; return; fi
	build "$M/m" "$M/m.o" > "$M/mb.log" 2>&1 || { echo "$N: mutation $3 does not build"; tail -3 "$M/mb.log"; return; }
	python3 "$PY" "$1" "$KO" "$M/m.o" --n 500 > "$M/m.log" 2>&1; rc=$?
	if [ $rc = 1 ] && grep -qE "^oracle_ho1224_t41 $2: [1-9][0-9]* mismatches in " "$M/m.log"; then
		echo "$N: mutation $3 killed ($(tail -1 "$M/m.log" | sed 's/^oracle_ho1224_t41 //'))"
	else
		echo "$N: mutation $3 survived or broke the oracle (rc $rc)"; tail -3 "$M/m.log"
	fi
}
mutant() {	# one mutant as a background job, at most $J at a time (each has its own tree copy and object)
	n=$((n + 1)); M=$W/j$n; mkdir -p "$M"
	( mutant1 "$@" ) > "$W/r.$n" 2>&1 &
	j=$((j + 1)); [ $j -lt $J ] || { wait; j=0; }
}
S='/^int32_t fs_resume_module(uintptr_t fs_arg)$/,/^}/'
mutant fsresume fs_resume_module fs_err_ptr "${S}s/    if (fs_arg == 0 || fs_arg >= (uintptr_t)-4095)/    if (fs_arg == 0)/"
mutant fsresume fs_resume_module fs_init_level "${S}s/    if ((int)fs->initialized < 2)/    if ((int)fs->initialized < 3)/"
mutant fsresume fs_resume_module fs_init_unsigned "${S}s/    if ((int)fs->initialized < 2)/    if (fs->initialized < 2)/"
mutant fsresume fs_resume_module fs_count_unsigned "${S}s/    if (LIFT_LIKELY(i >= (int)fs->channel_count)) {/    if (LIFT_LIKELY((unsigned int)i >= fs->channel_count)) {/"
mutant fsresume fs_resume_module fs_state_level "${S}s/    if (LIFT_LIKELY((int)channel->state < 3)) {/    if (LIFT_LIKELY((int)channel->state < 4)) {/"
mutant fsresume fs_resume_module fs_streaming_bit "${S}s/        if (LIFT_LIKELY(channel->queue.streaming \& 1))/        if (LIFT_LIKELY(channel->queue.streaming \& 2))/"
mutant fsresume fs_resume_module fs_first_only "${S}s/        buffer = (uintptr_t)node->next - offsetof(struct t41_frame_buffer, list);/        break;/"
mutant fsresume fs_resume_module fs_trace_line "${S}s/        isp_printf(0, t41_1139_10, t41_1139_61, 1380);/        isp_printf(0, t41_1139_10, t41_1139_61, 1381);/"
S='/^int32_t tisp_tmo_deinit(uint32_t chan_id)$/,/^}/'
mutant tmodeinit tisp_tmo_deinit tmo_global_order "${S}s/        \&statYOut, \&statYSum, \&statYNum, \&statYNumLast, \&diffLast2Later,/        \&statYOut, \&statYNum, \&statYSum, \&statYNumLast, \&diffLast2Later,/"
mutant tmodeinit tisp_tmo_deinit tmo_global_kept "${S}s/            \*global_objects\[i\] = 0;/            ;/"
mutant tmodeinit tisp_tmo_deinit tmo_member_order "${S}s/        static const unsigned int owned_offsets\[\] = { 8, 4, 12, 20 };/        static const unsigned int owned_offsets[] = { 4, 8, 12, 20 };/"
mutant tmodeinit tisp_tmo_deinit tmo_member_offset "${S}s/        static const unsigned int owned_offsets\[\] = { 8, 4, 12, 20 };/        static const unsigned int owned_offsets[] = { 8, 4, 12, 16 };/"
mutant tmodeinit tisp_tmo_deinit tmo_info_leak "${S}{/^        private_kfree(info);$/d}"
mutant tmodeinit tisp_tmo_deinit tmo_slot_kept "${S}s/^        tmo_info\[chan_id\] = 0;$/        ;/"
mutant tmodeinit tisp_tmo_deinit tmo_cb_kept "${S}s/^    callbacks\[64 \/ 4\] = 0;$/    ;/"
mutant tmodeinit tisp_tmo_deinit tmo_dma_left_on "${S}{/^        system_reg_write(0x1e020, 0);$/d}"
mutant tmodeinit tisp_tmo_deinit tmo_no_stream_stop "${S}{/^    t41_tmo_stream_stop();$/d}"
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; if grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i"; then k=$((k + 1)); else bad=1; fi; ! grep -q "is not seen through the forwarder" "$W/r.$i" || bad=1; done
[ $bad = 0 ] && [ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k source mutations killed"
