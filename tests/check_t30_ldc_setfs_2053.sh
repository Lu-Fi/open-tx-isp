#!/bin/sh
# check_t30_ldc_setfs_2053.sh [--mutate]   (openimp #2053, T30 ldc_core_ops_init 0x13f0c, /etc/sensor/ldc_<s>.bin)
#
# Vendor: 0x14064 lw s6,24(gp) (old addr_limit), 0x14074 sw zero,24(gp) (KERNEL_DS) before vfs_read 0x1413c, back
# at 0x14168 sw s6,24(gp) after filp_close 0x1415c.  The lift read into the kernel buffer at USER_DS, so vfs_read
# failed and the LDC file never loaded.  Ours sets KERNEL_DS right before the read (the vendor's alloc-failure exit
# leaves KERNEL_DS set; ours cannot: beyond vendor, docs/BEYOND_VENDOR.md).  Source guard + vendor sites; binary guard
# on our object: sw zero,24(gp) before the vfs_read call, sw <saved>,24(gp) after the filp_close call; the Unicorn
# oracle tests/bigI_t30_ldc_init.spec (the rest of the function) stays at 0 mismatches.  --mutate: without set_fs or
# without the restore (compiled into the object by t30_mutobj.sh) the binary guard must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
N=check_t30_ldc_setfs_2053
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
awk '/^int64_t ldc_core_ops_init\(uintptr_t a0, uint32_t a1\)$/ {p=1} p{print} p&&/^}/{exit}' "$F30" > "$W/f.c"
[ -s "$W/f.c" ] || { echo "$N: ldc_core_ops_init not found"; exit 1; }
allocexit() { awk '/Failed to alloc %lld KB buffer/ {p=NR} /filp_close\(/ && p {if (NR == p + 1) ok=1} END {exit !ok}' "$1"; }	# openimp #2228
allocexit "$W/f.c" || { echo "$N: the alloc-failure exit keeps the file open"; exit 1; }
sed '/Failed to alloc %lld KB buffer/{n;d;}' "$W/f.c" > "$W/g.c"; allocexit "$W/g.c" && { echo "$N: alloc-exit mutant survived"; exit 1; }
awk '/set_fs\(KERNEL_DS\);/ {a=NR} /vfs_read\(/ {b=NR} /filp_close\(/ {c=NR} /set_fs\(old_fs\);/ {d=NR}
     END {exit !(a && a < b && b < c && c < d)}' "$W/f.c" || { echo "$N: KERNEL_DS around vfs_read / filp_close missing (vendor 0x14074 / 0x14168)"; exit 1; }
OD=${MIPS_OBJDUMP:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ] || [ ! -x "$OD" ] || [ ! -r "${T30_CORE_O:-}" ]; then
	echo "$N: SKIP (T30_OEM_KO / T30_CORE_O / objdump missing; source ok)"; exit 0
fi
"$OD" -d --no-show-raw-insn "$T30_OEM_KO" --start-address=0x14064 --stop-address=0x1416c > "$W/d" 2>/dev/null
for p in '   14064:	lw	s6,24(gp)' '   14074:	sw	zero,24(gp)' '   14168:	sw	s6,24(gp)'; do
	grep -qF "$p" "$W/d" || { echo "$N: vendor site missing: $p"; exit 1; }
done
. "$H/t30_fixcheck_lib.sh"
binchk() {  # in instruction order (a store in a jalr delay slot runs before the call):
	# sw zero,24(gp) at or before the vfs_read call's delay slot; restore sw <reg>,24(gp) after the filp_close call
	t30_objfn "$1" ldc_core_ops_init > "$W/o"
	[ -s "$W/o" ] || { echo "$N: ldc_core_ops_init not in $1"; return 1; }
	# the address of filp_close may sit in a register for both calls (#2228 closes on the alloc-failure exit too):
	# rg = the register that holds it, f = the first call through it after the vfs_read call
	awk '/^ *[0-9a-f]+:\t/ {i++; ins=$0}
	     /R_MIPS_LO16\t/ {x=ins; sub(/^[^\t]*\t[a-z]+\t/, "", x); sub(/,.*/, "", x); if ($0 ~ /\tfilp_close$/) rg=x; else if (x == rg) rg=""}
	     /R_MIPS_LO16\tvfs_read$/ {wv=1}
	     /^ *[0-9a-f]+:\tjalr\t/ {if (wv && !v) v=i; else if (v && !f && rg != "" && $NF == rg) f=i}
	     /^ *[0-9a-f]+:\tsw\tzero,24\(gp\)$/ && !z {z=i}
	     /^ *[0-9a-f]+:\tsw\t[a-z][a-z0-9],24\(gp\)$/ && f && i > f + 1 && !r {r=i}
	     END {exit !(z && v && f && r && z <= v + 1 && v < f)}' "$W/o" ||
		{ echo "$N: no KERNEL_DS store before vfs_read / no restore after filp_close in the object"; return 1; }
	return 0
}
binchk "$T30_CORE_O" || exit 1
echo "$N: binary guard ok (tree object)"
if t30_have_oracle; then
	t30_dev_check bigI_t30_ldc_init "$(t30_dev t30_ldc_init)" || { echo "$N: oracle"; exit 1; }
else echo "$N: SKIP oracle (unicorn missing)"; exit 0; fi
[ $mut = 1 ] || exit 0
t30_kill_obj noset 's/^        set_fs(KERNEL_DS);$/        (void)0;/' binchk
t30_kill_obj norestore 's/^        set_fs(old_fs);$/        (void)old_fs;/' binchk
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
