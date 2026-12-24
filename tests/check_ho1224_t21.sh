#!/bin/sh
# check_ho1224_t21.sh [--mutate]   (Lu-Fi/openimp#1820, hand oracle 2026-12-24)
# T21 tx_isp_unlocked_ioctl and its helper t21_setbuf_core (driver/t21/tx_isp_t21_recovered.c): the automatic binary
# oracle cannot generate a spec (UNGEN: the stock function has the sensor dispatch and the link setup inline; ours
# calls tx_isp_dispatch_sensor_ioctl and t21_tx_isp_video_link_setup, which run here as part of the ioctl).
# The stock tx-isp-t21.ko function and our object (built here without inlining with the kernel recipe,
# tests/ho1224_kobj.sh) run in Unicorn on the same device graph and scripted user memory, every command of the
# switch: tools/ko_emu/oracle_ho1224_t21.py (what is compared, and what is ours only: its header).
# --mutate: the unchanged tree must pass first; then every source mutation is BUILT and must make the oracle report
# mismatches (a mutant that does not apply, does not build or stops the oracle is a failure).
# Inputs: T21_OEM_KO, the compile recipe (HO_KCC, else T21_KCC, else t21.cc next to T31_KCC), python3 with
# unicorn + pyelftools; without them SKIP.
N=check_ho1224_t21
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); PY=$R/tools/ko_emu/oracle_ho1224_t21.py
KO=${T21_OEM_KO:-}; U=tx_isp_t21_recovered
kcc=${HO_KCC:-${T21_KCC:-}}; [ -n "$kcc" ] || { [ -n "${T31_KCC:-}" ] && kcc=$(dirname "$T31_KCC")/t21.cc; }
if [ ! -r "$KO" ] || [ ! -r "$kcc" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T21_OEM_KO / compile recipe t21.cc / python3 unicorn+pyelftools missing)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
NOINL="-fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref"
build() {	# build <tree> <out.o>
	bash "$H/ho1224_kobj.sh" t21 $U "$2" "$1" $NOINL || { echo "$N: build of $U failed"; tail -5 "$2.log"; return 1; }
}
echo "$N: vendor ko md5 $(md5sum "$KO" | cut -c1-8)"
build "$R" "$W/base.o" || exit 1
python3 "$PY" "$KO" "$W/base.o" --n ${N_T21:-6000} > "$W/o.log" 2>&1 || { tail -14 "$W/o.log" | cut -c1-600; echo "$N: FAILED (differs from the vendor)"; exit 1; }
tail -3 "$W/o.log"
[ "$(grep -c ': 0 mismatches in [1-9]' "$W/o.log")" = 2 ] || { echo "$N: FAILED (oracle did not run)"; exit 1; }
echo "$N: ok (2 functions equal to the vendor)"
[ $mut = 1 ] || exit 0
k=0; n=0; bad=0; j=0; J=${HO_JOBS:-4}
mtree() {	# a copy of the tree: driver/t21 real files, everything else links
	rm -rf "$M/m"; mkdir -p "$M/m/driver/t21"
	for e in "$R"/*; do [ "$(basename "$e")" = driver ] || ln -s "$e" "$M/m/"; done
	for e in "$R"/driver/*; do [ "$(basename "$e")" = t21 ] || ln -s "$e" "$M/m/driver/"; done
	cp -a "$R/driver/t21/." "$M/m/driver/t21/"
}
mutant1() {	# mutant <function> <label> <sed script>
	mtree
	sed -i "$3" "$M/m/driver/t21/$U.c"
	if cmp -s "$M/m/driver/t21/$U.c" "$R/driver/t21/$U.c"; then echo "$N: mutation $2 did not change $U.c"; return; fi
	build "$M/m" "$M/m.o" > "$M/mb.log" 2>&1 || { echo "$N: mutation $2 does not build"; tail -3 "$M/mb.log"; return; }
	python3 "$PY" "$KO" "$M/m.o" --n 1500 > "$M/m.log" 2>&1; rc=$?
	if [ $rc = 1 ] && grep -qE "^oracle_ho1224_t21 $1: [1-9][0-9]* mismatches in " "$M/m.log"; then
		echo "$N: mutation $2 killed ($(grep -E "^oracle_ho1224_t21 $1: " "$M/m.log" | sed 's/^oracle_ho1224_t21 //'))"
	else
		echo "$N: mutation $2 survived or broke the oracle (rc $rc)"; tail -3 "$M/m.log" | cut -c1-300
	fi
}
mutant() {	# one mutant as a background job, at most $J at a time (each has its own tree copy and object)
	n=$((n + 1)); M=$W/j$n; mkdir -p "$M"
	( mutant1 "$@" ) > "$W/r.$n" 2>&1 &
	j=$((j + 1)); [ $j -lt $J ] || { wait; j=0; }
}
F=tx_isp_unlocked_ioctl
S='/^static long tx_isp_unlocked_ioctl(struct file \*file, unsigned int cmd,$/,/^}/'
mutant $F stream_on_arg "${S}s/\t\treturn tx_isp_video_s_stream(base, 1);/\t\treturn tx_isp_video_s_stream(base, 0);/"
mutant $F link_stream_off_arg "${S}s/\t\tret = tx_isp_video_link_stream(base, 0);/\t\tret = tx_isp_video_link_stream(base, 1);/"
mutant $F link_setup_index "${S}s/\t\tret = t21_tx_isp_video_link_setup(base, val);/\t\tret = t21_tx_isp_video_link_setup(base, val + 1);/"
mutant $F sensor_event_code "${S}s/\t\t\tcmd == 0x805056c1 ? 0x2000000 :/\t\t\tcmd == 0x805056c1 ? 0x2000001 :/"
mutant $F sensor_copy_back "${S}s/\t\tif (cmd == 0xc050561a \&\&/\t\tif (cmd == 0x805056c1 \&\&/"
mutant $F value_event_code "${S}s/\t\t\tcmd == 0x40045626 ? 0x2000003 : 0x2000004,/\t\t\tcmd == 0x40045626 ? 0x2000004 : 0x2000003,/"
mutant $F register_event_code "${S}s/\t\t\tcmd == 0x8038564f ? 0x200000f : 0x2000010,/\t\t\tcmd == 0x8038564f ? 0x2000010 : 0x200000f,/"
mutant $F register_copy_back "${S}s/\t\tif (cmd == 0xc0385650) {/\t\tif (cmd == 0x8038564f) {/"
mutant $F getbuf_size "${S}s/\t\tbuf\[1\] = size1 + (size1 >> 1) + w16 \* h16 \* 0x28;/\t\tbuf[1] = size1 + (size1 >> 1) + w16 * h16 * 0x14;/"
mutant $F buf_width_round "${S}s/\t\tw8 = (width + 7) \& ~7U;/\t\tw8 = (width + 15) \& ~15U;/"
mutant $F setbuf_size_check "${S}s/\t\tif ((uint32_t)buf\[1\] < total)/\t\tif ((uint32_t)buf[1] <= total)/"
mutant $F setbuf_second_plane "${S}s/\t\tsystem_reg_write(0x1b20, buf\[0\] + size1);/\t\tsystem_reg_write(0x1b20, buf[0] + size2);/"
mutant $F setbuf_last_plane "${S}s/\t\tsystem_reg_write(0x1b40, buf\[0\] + size1 + size2 + size3 \* 0x14);/\t\tsystem_reg_write(0x1b40, buf[0] + size1 + size2 + size3 * 0x28);/"
mutant $F setbuf_guard_off "${S}s/\t\t\tif (t21_qbuf_guard)/\t\t\tif (0)/"
mutant $F unknown_command "${S}{/^\tdefault:\$/{n;s/\t\treturn 0;/\t\treturn -ENOTTY;/}}"
mutant $F value_copy_in "${S}s/\t\tif (cmd == 0xc0045627 \&\&/\t\tif (1 \&\&/"
mutant $F setbuf_short_code "${S}{/\t\tif ((uint32_t)buf\[1\] < total)/{n;s/return -EFAULT;/return -EINVAL;/}}"
# the link setup behind 0x800456d0 (stock has it inline)
mutant $F link_missing_pad "/^static int t21_tx_isp_video_link_setup(void \*graph_obj, int32_t index)\$/,/^}/{/^\t\tif (!source || !sink)\$/{n;s/^\t\t\tcontinue;\$/\t\t\treturn -ENODEV;/}}"
mutant $F link_destroy_unhandled "/^static int t21_tx_isp_video_link_setup(void \*graph_obj, int32_t index)\$/,/^}/s/^\t\t\tif (ret == -515)\$/\t\t\tif (ret == -516)/"
mutant $F link_active_kept "/^static int t21_tx_isp_video_link_setup(void \*graph_obj, int32_t index)\$/,/^}/s/^\tgraph->active_link = index;\$/\t;/"
F=t21_setbuf_core
S='/^static struct t21_ispcore_state_view \*t21_setbuf_core(void \*priv)$/,/^}/'
mutant $F core_slot "${S}s/\tcore_sd = (void \*)isp->submods\[0\];/\tcore_sd = (void *)isp->submods[1];/"
mutant $F core_host "${S}s/\treturn core_sd->host;/\treturn (void *)core_sd;/"
mutant $F core_null_check "${S}{/\tif (!core_sd)/{N;d}}"
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; if grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i"; then k=$((k + 1)); else bad=1; fi; ! grep -q "is not seen through the forwarder" "$W/r.$i" || bad=1; done
[ $bad = 0 ] && [ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k source mutations killed"
