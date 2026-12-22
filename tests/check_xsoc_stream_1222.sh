#!/bin/sh
# check_xsoc_stream_1222.sh [--mutate]   (openimp #1742, #1743, #539; cross-SoC check of #1706 / #1716 / #1725)
# T21 / T23 / T30 stream switch and core ioctl against the stock modules:
#  - T23 ispcore_video_s_stream (stock 0x6a818): state 3 -> 4 / 4 -> 3 with the channel stream-off walk, the children
#    get video_ops->s_stream; T23 tx_isp_video_s_stream (stock 0x103c0) walks ops->video (+4), skips -ENOIOCTLCMD (-515),
#    unwinds only the started subdevs (#1743 point 3, beyond vendor like T21 / T30: oracle --unwind started);
#  - T21 tx_isp_video_s_stream returns 0 after a finished walk (stock 0x9368); T21 ispcore_core_ops_ioctl prints
#    "Failed to ioctl" for the subdev's own stage only (stock 0x3127c / 0x31328).
# Source guard always; oracles (python3 unicorn/pyelftools, <SOC>_OEM_KO and the unit object T21_RECOVERED_O /
# T23_CORE_O / T30_OPEN_O; else SKIP per SoC): tools/ko_emu/oracle_core_ops_ioctl_1706x.py,
# oracle_core_s_stream_1725x.py, oracle_video_s_stream_1725x.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${DRV_DIR:-$H/../driver}; K=$H/../tools/ko_emu; N=check_xsoc_stream_1222
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
# a function body by name; a prototype (ends with ";" before any "{") is skipped
fn() { awk -v n="$2" '!p && $0 ~ "^int32_t " n "\\(" {p=1; b=0; t=""} p{t = t $0 "\n"; if ($0 ~ /\{/) b=1; if (!b && $0 ~ /;[ \t]*$/) p=0} p&&/^}/{printf "%s", t; exit}' "$1"; }
# T21's stream walk has its loop braces in column 0: take the text up to the next function marker instead
fn21v() { awk '/^int32_t tx_isp_video_s_stream\(struct t21_video_graph_view \*dev, int32_t enable\)$/{p=1} p&&/WHOLE_DRIVER_CANDIDATE/{exit} p{print}' "$1"; }
src() {	# $1 = T21 source, $2 = T23 source
	fn "$2" ispcore_video_s_stream > "$T/a.c"; fn "$2" tx_isp_video_s_stream > "$T/b.c"; fn21v "$1" > "$T/c.c"; fn "$1" ispcore_core_ops_ioctl > "$T/d.c"
	for f in a b c d; do [ -s "$T/$f.c" ] || { echo "$N: function $f not found"; return 1; }; done
	grep -q 'ispcore_frame_channel_streamoff(chan->pad);' "$T/a.c" || { echo "$N: T23 core stream off does not stop the channels (stock 0x6a918)"; return 1; }
	grep -q 'if (core->state == 3)' "$T/a.c" && grep -q 'core->state = 4;' "$T/a.c" || { echo "$N: T23 core state does not go 3 -> 4 on stream on (stock 0x6a8e4)"; return 1; }
	grep -q 'result = video_ops->s_stream(child, enable);' "$T/a.c" || { echo "$N: T23 core does not call the child's s_stream (stock 0x6a984)"; return 1; }
	grep -q 'video = subdev->ops->video;' "$T/b.c" || { echo "$N: T23 graph stream switch does not use ops->video (stock 0x1041c)"; return 1; }
	grep -q 'if (result == 0 || result == -515)' "$T/b.c" || { echo "$N: T23 graph stream switch does not skip -515 (stock 0x10444)"; return 1; }
	grep -q '        while (i--) {' "$T/b.c" || { echo "$N: T23 graph stream unwind is not the started subdevs (#1743 point 3, beyond vendor)"; return 1; }
	tail -3 "$T/c.c" | grep -q '^return 0;$' || { echo "$N: T21 graph stream switch does not return 0 after the walk (stock 0x9368)"; return 1; }
	grep -B1 'isp_printf(2, "%s %d Failed to ioctl!' "$T/d.c" | grep -q 'if (i < 0)' || { echo "$N: T21 core ioctl prints for a child error (stock 0x31328 returns silently)"; return 1; }
	return 0
}
src "$D/t21/tx_isp_t21_recovered.c" "$D/t23/tx_isp_t23_core.c" || exit 1
if [ $mut = 1 ]; then
	n=0
	while read -r soc s; do
		f=$D/t21/tx_isp_t21_recovered.c; g=$D/t23/tx_isp_t23_core.c
		if [ "$soc" = t21 ]; then sed "$s" "$f" > "$T/m.c"; cmp -s "$f" "$T/m.c" && { echo "$N: mutant did not apply: $s"; exit 1; }; src "$T/m.c" "$g" >/dev/null && { echo "$N: mutant survived: $s"; exit 1; }
		else sed "$s" "$g" > "$T/m.c"; cmp -s "$g" "$T/m.c" && { echo "$N: mutant did not apply: $s"; exit 1; }; src "$f" "$T/m.c" >/dev/null && { echo "$N: mutant survived: $s"; exit 1; }; fi
		n=$((n + 1))
	done <<'EOM'
t23 s/ispcore_frame_channel_streamoff(chan->pad);/;/
t23 s/        if (core->state == 3)$/        if (core->state == 4)/
t23 s/result = video_ops->s_stream(child, enable);/result = ((int32_t (*)(void *, int32_t))(void *)video_ops)(child, enable);/
t23 s/        video = subdev->ops->video;$/        video = (void *)subdev->ops->internal;/
t23 s/if (result == 0 || result == -515)/if (result == 0 || result == -0x2003)/
t23 s/        while (i--) {/        for (; i != 0; i--) {/
t21 s/^return 0;$/return result;/
t21 s/^\t\t\tif (i < 0)$/\t\t\tif (i >= -1)/
EOM
	echo "$N: $n/8 source mutants killed"
fi
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "$N: source ok, oracles SKIP (python3 unicorn+pyelftools)"; exit 0; }
ran=""
one() {	# $1 soc, $2 vendor ko, $3 our object, $4 unwind mode of the graph oracle, $5 core stream oracle (1) or not
	[ -r "$2" ] && [ -r "$3" ] || { echo "$N: $1 oracles SKIP (vendor ko / unit object)"; return 0; }
	o=$(python3 "$K/oracle_core_ops_ioctl_1706x.py" "$2" "$3" --n "${NN:-800}" 2>&1 | tail -1)
	echo "$o" | grep -q ' 0 mismatches .*never run: -$' || { echo "$N: $1 core ioctl oracle FAIL: $o"; return 1; }
	o=$(python3 "$K/oracle_video_s_stream_1725x.py" "$2" "$3" --unwind "$4" --n "${NN:-800}" 2>&1 | tail -1)
	echo "$o" | grep -q ' 0 mismatches .*never run: -$' || { echo "$N: $1 graph stream oracle FAIL: $o"; return 1; }
	if [ "$5" = 1 ]; then
		o=$(python3 "$K/oracle_core_s_stream_1725x.py" "$1" "$2" "$3" --n "${NN:-800}" 2>&1 | tail -1)
		echo "$o" | grep -q ' 0 mismatches .*never run: -$' || { echo "$N: $1 core stream oracle FAIL: $o"; return 1; }
	fi
	if [ $mut = 1 ]; then
		# a lean mutant set (make check runs under a time limit); each tool has more: --mutate 1..5 / 1..4 / 1..6
		for k in 1 4; do python3 "$K/oracle_core_ops_ioctl_1706x.py" "$2" "$3" --n 200 --mutate $k >/dev/null 2>&1 || { echo "$N: $1 core ioctl oracle mutant $k survived"; return 1; }; done
		for k in 2 3; do python3 "$K/oracle_video_s_stream_1725x.py" "$2" "$3" --unwind "$4" --n 200 --mutate $k >/dev/null 2>&1 || { echo "$N: $1 graph stream oracle mutant $k survived"; return 1; }; done
		[ "$5" != 1 ] || for k in 1 3 6; do python3 "$K/oracle_core_s_stream_1725x.py" "$1" "$2" "$3" --n 200 --mutate $k >/dev/null 2>&1 || { echo "$N: $1 core stream oracle mutant $k survived"; return 1; }; done
	fi
	ran="$ran $1"
}
one t21 "${T21_OEM_KO:-}" "${T21_RECOVERED_O:-}" started 1 || exit 1
one t23 "${T23_OEM_KO:-}" "${T23_CORE_O:-}" started 1 || exit 1
one t30 "${T30_OEM_KO:-}" "${T30_OPEN_O:-}" started 0 || exit 1
echo "$N: ok (source; oracles:${ran:- none})"
