#!/bin/sh
# check_t21_rev1224b.sh [--mutate]   (T21 driver review 2026-12-24: openimp #1967, #1968, #1969, #1970, #1976)
# Vendor tx-isp-t21.ko against our object in Unicorn:
#  - ispcore_interrupt_service_routine: pending day-night / CSC / mirror / flip / first_into work only on a channel 0
#    frame done with a frame in the FIFO (#1967); frame_channel_unlocked_ioctl commands 0x404c56c4, 0x800456c5,
#    0xc04c56d6 (#1968): tools/ko_emu/oracle_t21_isr_fc.py
#  - beyond vendor (tools/ko_emu/oracle_t21_life1224.py): the core IRQ line is enabled / disabled only on a change
#    and disabled outside the lock (#1969); the exit event on a never initialised event queue returns (#1976)
# Source guard (always, own code without a vendor twin): the V4L2 bridge DQBUF drops video->lock around the wait
# and hands the caller's O_NONBLOCK to the frame channel (#1970).
# --mutate: every source mutation is BUILT (tests/t21_rev1224_obj.sh, T21_KBUILD_CMD) and must make its oracle
# report mismatches; the #1970 mutants must fail the source guard.
# Inputs: T21_OEM_KO, T21_RECOVERED_NOINL_O, python3 unicorn + pyelftools; else SKIP.
N=check_t21_rev1224b
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); D=$R/driver/t21
IO=$R/tools/ko_emu/oracle_t21_isr_fc.py; LO=$R/tools/ko_emu/oracle_t21_life1224.py
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
v4l2() {	# v4l2 <dir with the T21 sources>: the DQBUF handler of the bridge
	awk '/^static int tx_isp_t21_dequeue_buffer\(/{p=1} p{print} p&&/^}/{exit}' "$1/tx_isp_t21_v4l2.c" | awk '
		/mutex_unlock\(&video->lock\);/ {u = NR}
		/tx_isp_t21_capture_ioctl_flags\(TX_ISP_T21_CAPTURE_CHANNEL,/ {c = NR}
		/&legacy, file->f_flags\);/ {f = NR}
		/mutex_lock\(&video->lock\);/ {l = NR}
		/!video->buffers\[legacy.index\]\)/ {x = NR}
		/tx_isp_t21_capture_ioctl\(/ {old = 1}
		END {exit !(u && c && f && l && x && u < c && c <= f && f < l && l < x && !old)}' || return 1
	grep -q '^	file.f_flags = f_flags & O_NONBLOCK;$' "$1/tx_isp_t21_recovered.c" || return 1
	awk '/^	case 0xc0445611: \{$/{p=1} p&&/f_flags & O_NONBLOCK/{ok=1} p&&/^	case 0x/&&!/0xc0445611/{exit} END{exit !ok}' "$1/tx_isp_t21_recovered.c"
}
v4l2 "$D" || { echo "$N: FAILED (V4L2 bridge DQBUF: lock drop / O_NONBLOCK / buffer re-check missing)"; exit 1; }
echo "$N: source ok"
if [ $mut = 1 ]; then
	vm() { mkdir -p "$W/v"; cp "$D/tx_isp_t21_v4l2.c" "$D/tx_isp_t21_recovered.c" "$W/v/"; sed -i "$3" "$W/v/$2"
		cmp -s "$W/v/$2" "$D/$2" && { echo "$N: source mutation $1 did not change $2"; exit 1; }
		v4l2 "$W/v" && { echo "$N: source mutation $1 survived"; exit 1; }; echo "$N: source mutation $1 killed"; }
	vm dqbuf_keeps_lock tx_isp_t21_v4l2.c '/^static int tx_isp_t21_dequeue_buffer(/,/^}/{/mutex_unlock(&video->lock);/d}'
	vm dqbuf_no_flags tx_isp_t21_v4l2.c 's/&legacy, file->f_flags);/\&legacy, 0);/'
	vm dqbuf_no_recheck tx_isp_t21_v4l2.c '/!video->buffers\[legacy.index\])/d'
	vm dqbuf_relock_late tx_isp_t21_v4l2.c '/^static int tx_isp_t21_dequeue_buffer(/,/^}/{/^	mutex_lock(&video->lock);$/d;s/^	buffer->index = legacy.index;$/	mutex_lock(\&video->lock);\n&/}'
	vm flags_dropped tx_isp_t21_recovered.c 's/^	file.f_flags = f_flags & O_NONBLOCK;$/	file.f_flags = 0;/'
fi
KO=${T21_OEM_KO:-}
if [ ! -r "$KO" ] || [ ! -r "${T21_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T21_OEM_KO / T21_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$IO" "$KO" "$T21_RECOVERED_NOINL_O" > "$W/i.log" 2>&1 || { tail -6 "$W/i.log" | cut -c1-600; echo "$N: FAILED (ISR / frame channel oracle)"; exit 1; }
python3 "$LO" "$KO" "$T21_RECOVERED_NOINL_O" > "$W/l.log" 2>&1 || { tail -6 "$W/l.log" | cut -c1-600; echo "$N: FAILED (lifecycle oracle)"; exit 1; }
tail -2 "$W/i.log"; tail -2 "$W/l.log"
[ "$(cat "$W/i.log" "$W/l.log" | grep -c ': 0 mismatches in [1-9]')" = 4 ] || { echo "$N: FAILED (an oracle did not run)"; exit 1; }
echo "$N: ok (vendor == ours; beyond-vendor guards hold)"
[ $mut = 1 ] || exit 0
B=$H/t21_rev1224_obj.sh
sh "$B" --noinline "$R" "$W/probe.o" > "$W/probe.log" 2>&1; brc=$?
if [ $brc = 3 ]; then
	echo "$N --mutate: SKIP (no T21 compile recipe: T21_KCC / T31_KCC / T21_KBUILD_CMD)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
[ $brc = 0 ] || { tail -3 "$W/probe.log"; echo "$N --mutate: FAILED (the tree does not build)"; exit 1; }
k=0; n=0; j=0; J=${HO_JOBS:-4}; U=tx_isp_t21_recovered.c
mutant1() {	# <oracle part: isr|fc|irq|event> <label> <sed script>
	M=$W/j$n/m; mkdir -p "$M/driver/t21"
	for e in "$R"/*; do [ "$(basename "$e")" = driver ] || ln -s "$e" "$M/"; done
	for e in "$R"/driver/*; do [ "$(basename "$e")" = t21 ] || ln -s "$e" "$M/driver/"; done
	cp -a "$D/." "$M/driver/t21/"
	sed -i "$3" "$M/driver/t21/$U"
	if cmp -s "$M/driver/t21/$U" "$D/$U"; then echo "$N: mutation $2 did not change $U"; return; fi
	sh "$B" --noinline "$M" "$M.o" > "$M.log" 2>&1 || { echo "$N: mutation $2 does not build"; tail -3 "$M.log"; return; }
	case $1 in
	isr) python3 "$IO" "$KO" "$M.o" --only isr --n 2000 > "$M.out" 2>&1; pat='ispcore_interrupt_service_routine: [1-9][0-9]* mismatches' ;;
	fc) python3 "$IO" "$KO" "$M.o" --only fc --n 2000 > "$M.out" 2>&1; pat='frame_channel_unlocked_ioctl: [1-9][0-9]* mismatches' ;;
	irq) python3 "$LO" "$KO" "$M.o" --n 1500 > "$M.out" 2>&1; pat='life1224 irq: [1-9][0-9]* mismatches' ;;
	event) python3 "$LO" "$KO" "$M.o" --n 200 > "$M.out" 2>&1; pat='life1224 event: [1-9][0-9]* mismatches' ;;
	esac
	if grep -q "$pat" "$M.out"; then echo "$N: mutation $2 killed ($(grep -o "$pat[^(]*" "$M.out" | head -1))"; return; fi
	echo "$N: mutation $2 survived or broke the oracle"; tail -3 "$M.out" | cut -c1-300
}
mutant() { n=$((n + 1)); ( mutant1 "$@" ) > "$W/r.$n" 2>&1 & j=$((j + 1)); [ $j -lt $J ] || { wait; j=0; }; }
I='/^int32_t ispcore_interrupt_service_routine(uintptr_t param146)$/,/^}/'
mutant isr work_on_every_channel "${I}s/^\t\tif (channel == 0)\$/\t\tif (1)/"
mutant isr work_on_every_irq "${I}s/^\tfor (channel = 0; channel < 3; channel++) {\$/\tt21_core_isr_frame_done(runtime);\n&/"
mutant isr work_with_empty_fifo "${I}{/^\t\t\t\tisp_err23++;\$/{n;s/^\t\t\tcontinue;\$/\t\t\t{ if (channel == 0) t21_core_isr_frame_done(runtime); continue; }/}}"
mutant isr work_on_channel_1 "${I}s/^\t\tif (channel == 0)\$/\t\tif (channel == 1)/"
G='/^static void t21_core_isr_frame_done(struct t21_ispcore_irq_view \*runtime)$/,/^}/'
mutant isr mirror_value "${G}s/tisp_mirror_enable(runtime->hflip != 0);/tisp_mirror_enable(runtime->vflip != 0);/"
mutant isr day_flag_not_set "${G}s/^\t\tcsc_day_pending = 1;\$/\t\tcsc_day_pending = 0;/"
mutant isr top_sel_again "${G}s/^\t\tfirst_into = 0;\$/\t\tfirst_into = 2;/"
C='/^static long frame_channel_unlocked_ioctl(struct file \*file, unsigned int cmd,$/,/^}/'
mutant fc get_fmt_event "${C}s/\t\t\t\t\t\t  0x3000001, &format);/\t\t\t\t\t\t  0x3000002, \&format);/"
mutant fc get_fmt_colorspace "${C}s/^\t\tformat.colorspace = 8;\$/\t\tformat.colorspace = 0;/"
mutant fc get_fmt_not_stored "${C}{/^\tcase 0x404c56c4: {\$/,/^\t}\$/{/memcpy(&ch->format, &format, sizeof(format));/d}}"
mutant fc banks_bad_pointer "${C}s/^\t\tif (!argp || arg > 0xfffff000UL) {\$/\t\tif (0) {/"
mutant fc banks_restart_code "${C}{/^\tcase 0x800456c5: {\$/,/^\t}\$/{s/if (ret \&\& ret != -ENOIOCTLCMD) {/if (ret) {/}}"
mutant fc crop_event "${C}s/\t\t\t\t\t\t  0x3000009, &format);/\t\t\t\t\t\t  0x3000002, \&format);/"
mutant fc crop_field_default "${C}{/^\tcase 0xc04c56d6: {\$/,/^\t}\$/{s/^\t\tif (!format.field)\$/\t\tif (0)/}}"
mutant fc crop_copy_error "${C}{/^\tcase 0xc04c56d6: {\$/,/^\t}\$/{s/return -ENOMEM;/return -EFAULT;/}}"
mutant irq enable_every_time 's/^\tif (callback \&\& t21_core_irq_line_on != (void \*)lock) {$/\tif (callback) {/'
mutant irq disable_every_time 's/^\t    t21_core_irq_line_on == (void \*)lock) {$/\t    1) {/'
mutant irq disable_under_lock '/^int32_t tx_isp_disable_irq(uintptr_t param148)$/,/^}/{s/^\t\tcallback = ((struct t21_irq_hook_view \*)param148)->disable;$/&\n\t\tcallback(lock, flags);\n\t\tcallback = NULL;/}'
mutant irq free_keeps_line 's/^\tif (t21_core_irq_line_on == (void \*)irq_info)$/\tif (0)/'
mutant event queue_guard_off 's/^\tif (!tevent_info.free.next) {$/\tif (0) {/'
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i" && k=$((k + 1)); done
[ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k source mutations killed"
