#!/bin/sh
# check_t30_inline_helpers_539.sh [--mutate]   (openimp #539, T30 helpers the vendor inlines)
#
# t30_g_ctrl_copy_out and t30_customer_write_fields are named helpers of the readable T30 rewrites; the vendor ko
# has no such symbols because it inlines the same code:
#   t30_g_ctrl_copy_out         access_ok + __copy_user of the TEMPER (8 bytes) / DRC (12 bytes) attribute inside
#                               apical_isp_core_ops_g_ctrl 0x8a14 (OEM 0x8c84..0x8ca8)
#   t30_customer_write_fields   the masked read-modify-write rows of apical_custom_initialization 0xfd70
# Proof = the vendor oracle of the callers (tools/ko_emu/t33_binoracle.py; tests/tr1222_t30_gctrl.spec with both
# addr_limit values, tests/bigI_t30_custom_init*.spec with the register window) on the built object: 0 mismatches.
# --mutate: every helper mutation below is compiled into a copy of tx_isp_t30_recovered.o (the Kbuild command of the
# tree's own build, tests/t30_mutobj.sh) and must give mismatches in the same oracle run (K/K killed).
# Needs T30_OEM_KO + T30_CORE_O (tools/oracle_env.sh) + unicorn, else SKIP (exit 0 with a SKIP line).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
D30=$(cd "$H/../driver/t30" && pwd)
F30=$D30/tx_isp_t30_recovered.c
N=check_t30_inline_helpers_539
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
need() { grep -qF -- "$2" "$1" || { echo "$N: missing in $(basename "$1"): $2"; return 1; }; }
need "$F30" 'static void t30_g_ctrl_copy_out(uint32_t *ctl, const uint8_t *block, uint32_t len)' &&
need "$F30" '		t30_g_ctrl_copy_out(ctl, attr, 8);' && need "$F30" '		t30_g_ctrl_copy_out(ctl, attr, 12);' &&
need "$F30" 'static void t30_customer_write_fields(const uint32_t *customer, const struct t30_customer_field *field,' &&
need "$F30" '		APICAL_WRITE_32(field->reg, (value & field->mask) | (old & ~field->mask));' || exit 1
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ] || [ ! -r "${T30_CORE_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T30_OEM_KO / T30_CORE_O / unicorn missing; source ok)"; exit 0
fi
orc() {  # $1 = object, $2 = spec name: prints the binoracle tail line
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T30_OEM_KO" "$1" "$H/$2.spec" --n "${NC:-300}" --faultequal --max-fault-pct 50 2>&1 | tail -1
}
G="tr1222_t30_gctrl"; C="bigI_t30_custom_init bigI_t30_custom_init0"
for s in $G $C; do
	out=$(orc "$T30_CORE_O" $s)
	echo "$out" | grep -q ' 0 mismatches$' || { echo "$N: oracle $s on the tree object: $out"; exit 1; }
done
echo "$N: oracle ok (t30_g_ctrl_copy_out via $G, t30_customer_write_fields via $C: vendor == ours)"
[ $mut = 1 ] || exit 0
k=0; n=0
mutant() {  # $1 = name, $2 = sed script, $3 = specs that must mismatch
	n=$((n + 1))
	sed "$2" "$F30" > "$W/m.c"
	cmp -s "$F30" "$W/m.c" && { echo "$N: mutant $1 not applied"; return; }
	sh "$H/t30_mutobj.sh" "$W/m.c" "$W/m.o" || { echo "$N: mutant $1 does not build (no proof)"; return; }
	for s in $3; do
		out=$(orc "$W/m.o" $s)
		echo "$out" | grep -q ' 0 mismatches$' || { k=$((k + 1)); echo "$N: mutant $1 killed by $s ($out)"; return; }
	done
	echo "$N: mutant $1 SURVIVED"
}
mutant g_nocheck 's/^\tif (((user + len) | user) \& T30_GP_ADDR_LIMIT())$/\tif (0)/' "$G"
mutant g_shortlen 's/^\t__copy_user((void \*)user, block, len);$/\t__copy_user((void *)user, block, len - 1);/' "$G"
mutant g_nocopy 's/^\t__copy_user((void \*)user, block, len);$/\t(void)block;/' "$G"
mutant c_nokeep 's/(value \& field->mask) | (old \& ~field->mask)/(value \& field->mask)/' "$C"
mutant c_keepinv 's/| (old \& ~field->mask)/| (old \& field->mask)/' "$C"
mutant c_word 's/value = customer\[field->word\];/value = customer[field->word + 1];/' "$C"
mutant c_lastrow 's/for (; count; count--, field++) {/for (; count > 1; count--, field++) {/' "$C"
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
