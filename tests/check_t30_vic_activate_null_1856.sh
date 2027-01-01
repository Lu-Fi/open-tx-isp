#!/bin/sh
# check_t30_vic_activate_null_1856.sh [--mutate]   (openimp #1856, T30 tx_isp_vic_activate_subdev 0xd80)
#
# A NULL subdev returns -EINVAL like the vendor: 0xd80 beqz a0 -> 0xe60 jr ra with li v0,-22 in the delay slot
# (0xe64).  The old lift returned 0.  Source guard: the NULL test shares the -EINVAL exit and no "return 0" is left
# before the lock.  Vendor part (T30_OEM_KO + mipsel objdump, else only the source part): the three sites; with
# T30_CORE_O the Unicorn oracle tests/t30_vic_activate_null_1856.spec (NULL argument) must give 0 mismatches.
# --mutate: the old "if (!sd) return 0;" form must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
fn() { awk 'index($0, "int32_t tx_isp_vic_activate_subdev(struct tx_isp_t30_subdev *sd)") == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
chk() {  # $1 = source file
	fn "$1" > "$W/f.c"
	[ -s "$W/f.c" ] || { echo "check_t30_vic_activate_null_1856: function not found"; return 1; }
	grep -q '^	if (!sd || IS_ERR(sd))$' "$W/f.c" ||
		{ echo "check_t30_vic_activate_null_1856: NULL subdev does not take the -EINVAL exit (vendor 0xd80 -> 0xe60)"; return 1; }
	sed -n '1,/private_mutex_lock/p' "$W/f.c" | grep -q 'return 0;' &&
		{ echo "check_t30_vic_activate_null_1856: a 'return 0' before the lock (old NULL path)"; return 1; }
	grep -q '^	ret = -EINVAL;$' "$W/f.c" || { echo "check_t30_vic_activate_null_1856: -EINVAL exit missing"; return 1; }
	return 0
}
chk "$F30" || exit 1
if [ $mut = 1 ]; then
	awk '/^int32_t tx_isp_vic_activate_subdev\(struct tx_isp_t30_subdev \*sd\)$/ {p=1}
	     p && /^\tif \(!sd \|\| IS_ERR\(sd\)\)$/ {print "\tif (!sd)\n\t\treturn 0;\n\tif (IS_ERR(sd))"; p=0; next} {print}' "$F30" > "$W/m.c"
	cmp -s "$F30" "$W/m.c" && { echo "check_t30_vic_activate_null_1856: mutant not applied"; exit 1; }
	chk "$W/m.c" >/dev/null && { echo "check_t30_vic_activate_null_1856: old NULL form survived"; exit 1; }
fi
OD=${MIPS_OBJDUMP:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ] || [ ! -x "$OD" ]; then
	echo "check_t30_vic_activate_null_1856: source ok (mutate=$mut); SKIP (vendor sites not checked: T30_OEM_KO / objdump missing)"
	exit 0
fi
"$OD" -d --no-show-raw-insn "$T30_OEM_KO" --start-address=0xd80 --stop-address=0xe68 > "$W/d" 2>/dev/null
for p in '     d80:	beqz	a0,e60 <tx_isp_vic_activate_subdev+0xe0>' '     e60:	jr	ra' '     e64:	li	v0,-22'; do
	grep -qF "$p" "$W/d" || { echo "check_t30_vic_activate_null_1856: vendor site missing: $p"; exit 1; }
done
if [ -r "${T30_CORE_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	# Unicorn: NULL argument, stock vs our object (old lift: 20/20 mismatches, return 0 vs -22)
	out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T30_OEM_KO" "$T30_CORE_O" "$H/t30_vic_activate_null_1856.spec" --n 20 2>&1 | tail -1)
	echo "$out" | grep -q '^t33_binoracle: 20 cases, 0 mismatches$' || { echo "check_t30_vic_activate_null_1856: oracle: $out"; exit 1; }
	echo "check_t30_vic_activate_null_1856: ok (source, mutate=$mut, 3 vendor sites, oracle $out)"
	exit 0
fi
echo "check_t30_vic_activate_null_1856: ok (source, mutate=$mut, 3 vendor sites; SKIP (oracle not run: T30_CORE_O / unicorn missing))"
