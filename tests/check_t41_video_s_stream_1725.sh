#!/bin/sh
# check_t41_video_s_stream_1725.sh [--mutate]   (openimp #1725, #539; cross-SoC check of #1661 / #1716)
# T41 ispcore_video_s_stream vs stock tx-isp-t41.ko 0x72cd8: the input state is compared signed (0x72d3c slti) and a
# not-ready input returns -1 (0x72d84); the ISP start / stop runs also after a child's stream callback failed, the
# child's error is returned (0x72ed4 .. 0x72f08).
# Source guard; oracle (T41_OEM_KO + T41_NOINL_O = tx_isp_t41_recovered.o built with -fno-inline, python3
# unicorn/pyelftools; else SKIP): tools/ko_emu/oracle_t41_video_s_stream_539x.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int ispcore_video_s_stream\(void \*sd_arg, int32_t \*stream_arg\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_video_s_stream_1725: ispcore_video_s_stream not found"; return 1; }
	grep -q 'if ((int32_t)\*state < 3) {' "$T/fn.c" || { echo "check_t41_video_s_stream_1725: the input state is not compared signed (stock 0x72d3c slti)"; return 1; }
	grep -A5 'if ((int32_t)\*state < 3) {' "$T/fn.c" | grep -q '^        return -1;$' || { echo "check_t41_video_s_stream_1725: a not-ready input does not return -1 (stock 0x72d84)"; return 1; }
	if grep -q 'if (!ret || ret == -ENOIOCTLCMD) {' "$T/fn.c"; then
		echo "check_t41_video_s_stream_1725: the ISP start / stop is skipped after a child error (stock 0x72ed4 runs it)"; return 1; fi
	grep -q '^    return ret == -ENOIOCTLCMD ? 0 : ret;$' "$T/fn.c" || { echo "check_t41_video_s_stream_1725: the child's error is not returned (stock 0x72f08)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	for s in 's/if ((int32_t)\*state < 3) {/if (*state < 3) {/' 's/^        return -1;$/        return -EINVAL;/' \
		's/^    return ret == -ENOIOCTLCMD ? 0 : ret;$/    return 0;/'; do
		sed "$s" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_video_s_stream_1725: mutant did not apply: $s"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_video_s_stream_1725: mutant survived: $s"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_video_s_stream_1725: $n/3 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_video_s_stream_1725: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
out=$(python3 "$K/oracle_t41_video_s_stream_539x.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-800}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches .*never run: -$' || { echo "check_t41_video_s_stream_1725: oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	for k in 1 2 3 4 5 6; do
		python3 "$K/oracle_t41_video_s_stream_539x.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 300 --mutate $k >/dev/null 2>&1 || { echo "check_t41_video_s_stream_1725: oracle mutant $k survived"; exit 1; }
	done
fi
echo "check_t41_video_s_stream_1725: oracle ok ($out)"
