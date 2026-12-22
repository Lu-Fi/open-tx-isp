#!/bin/sh
# check_t41_vic_cmd_set_1732.sh [--mutate]   (openimp #1732, #539)
# T41 t41_isp_vic_cmd_set (.write of /proc/jz/isp/isp-w02) vs stock isp_vic_cmd_set, tx-isp-t41.ko 0x3904:
# a 5-byte "dir" write clears the snapraw directory like stock 0x40f4 (memset, memcpy of count - 5 = 0); shorter
# writes keep our length test (stock would copy ~4 GB).  The function reads the VIC device through
# struct t41_vic_snap_dev, not through raw offsets.
# Source guard; oracle (T41_OEM_KO + T41_NOINL_O = tx_isp_t41_recovered.o built with -fno-inline, python3
# unicorn/pyelftools; else SKIP): tools/ko_emu/oracle_t41_vic_cmd_set_539aa.py (its header lists what is ours).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c; me=check_t41_vic_cmd_set_1732
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^noinline ssize_t t41_isp_vic_cmd_set\(struct file \*file, const char __user \*ubuf, size_t count, loff_t \*ppos\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "$me: t41_isp_vic_cmd_set not found"; return 1; }
	awk '/t41w_cmd\(buf, t41w_c_dir, 3\)/{p=1} p{print} p&&/t41w_dirset/{exit}' "$T/fn.c" > "$T/dir.c"
	grep -q 'if (count >= 5) {' "$T/dir.c" || { echo "$me: a 5-byte dir write must clear the directory (stock 0x40f4, no length test)"; return 1; }
	[ "$(awk '/if \(count >= 5\) \{/{p=1} p&&/memset\(t41_vic_dir_buf, 0, sizeof\(t41_vic_dir_buf\)\);|memcpy\(t41_vic_dir_buf, buf \+ 4, count - 5\);/{n++} p&&/^\t\t}/{exit} END{print n+0}' "$T/dir.c")" = 2 ] ||
		{ echo "$me: dir: memset and memcpy(count - 5) belong under the count >= 5 test"; return 1; }
	grep -q 'if (count > 0x43) {' "$T/dir.c" || { echo "$me: dir: writes of 68 bytes and more are refused (stock 0x40c4 sltiu 68)"; return 1; }
	if grep -q '(vic + 0x\|(attr + 0x' "$T/fn.c"; then echo "$me: raw VIC / attribute offsets are back (use struct t41_vic_snap_dev / t41_vic_snap_attr)"; return 1; fi
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/^\t\tif (count >= 5) {/\t\tif (count > 5) {/' \
		 's/^\t\tif (count > 0x43) {/\t\tif (count > 0x44) {/' \
		 's/^\t\t\tmemset(t41_vic_dir_buf, 0, sizeof(t41_vic_dir_buf));$/\t\t\tif (count > 5) memset(t41_vic_dir_buf, 0, 64);/' \
		 's/^\t\tif (dev->width > 0xf00) {/\t\tif (*(uint32_t *)(vic + 0x114) > 0xf00) {/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "$me: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "$me: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "$me: $k/$k source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$me: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
out=$(python3 "$K/oracle_t41_vic_cmd_set_539aa.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-800}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches .*never run: -$' || { echo "$me: oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	k=1
	while [ $k -le 8 ]; do
		python3 "$K/oracle_t41_vic_cmd_set_539aa.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 300 --mutate $k >/dev/null 2>&1 || { echo "$me: oracle mutant $k survived"; exit 1; }
		k=$((k + 1))
	done
fi
echo "$me: oracle ok ($out)"
