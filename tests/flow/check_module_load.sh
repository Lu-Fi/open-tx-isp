#!/bin/sh
# check_module_load.sh SOC [--mutate]: does the module that ships load, unload and load again?
#   1. builds tx-isp-<soc>.ko with the kernel's own Kbuild (build_ko.sh)
#   2. every undefined symbol is exported by that kernel (check_ko_symbols.sh)
#   3. init_module / probe / remove / cleanup_module run in the emulator (load.py), with the default parameters and with
#      the ones the firmware passes; nothing the module took may be left, a WARN or a wild access is red
#   4. the parameter defaults equal params_<soc>.txt and the text of their own description
# A missing input is red with its name; there is no SKIP.  FLOW_DIR = keep the build there.
set -u
soc=${1:?soc}; N=module_load_$soc; H=$(cd "$(dirname "$0")" && pwd); D=${FLOW_DIR:-}
[ -n "$D" ] || { D=$(mktemp -d) || exit 1; trap 'rm -rf "$D"' EXIT; }
red() { echo "$N: RED: $*"; exit 1; }
python3 -c 'import unicorn, elftools' 2>/dev/null || red "INPUT MISSING: python3 with unicorn and pyelftools"
case $soc in		# parameters of the images (package/open-tx-isp, board configs)
t23) fw="direct_mode=0 isp_memopt=1 print_level=1 fast_start=1" ;;
t40) fw="isp_clk=300000000 print_level=1" ;;
t41) fw="clk_name=vpll isp_clk=300000000 clka_name=sclka isp_clka=550000000 clks_name=sclka isp_clks=550000000 direct_mode=0 tx_isp_bringup_level=3" ;;
*) red "no firmware parameters listed for $soc" ;;
esac
one() {	# DIR [driver tree]
	"$H/build_ko.sh" "$soc" "$@" || return 1
	CROSS_COMPILE=$(cat "$1/cross") sh "$H/../check_ko_symbols.sh" "$1/Module.symvers" "$1/tx-isp.ko" || return 1
	python3 "$H/load.py" "$soc" "$1" "$H/params_$soc.txt" --known "$H/known.txt" || return 1
	python3 "$H/load.py" "$soc" "$1" "$H/params_$soc.txt" --known "$H/known.txt" --opts "$fw"
}
one "$D/k" || red "see the lines above"
echo "$N: ok"
[ "${2:-}" = --mutate ] || exit 0
# the faults this test exists for, planted into a copy of the driver
f=$(ls "$H/../../driver/$soc/tx_isp_${soc}_core.c" "$H/../../driver/$soc/tx_isp_${soc}_recovered.c" 2>/dev/null | head -1); [ -n "$f" ] || red "main source of driver/$soc not found"
k=0
while IFS='|' read -r what find put; do
	rm -rf "$D/drv"; cp -r "$H/../../driver" "$D/drv"; g=$D/drv/$soc/$(basename "$f")
	python3 "$H/plant.py" "$g" "$find" "$put" || red "mutant does not apply: $what"
	if one "$D/m" "$D/drv" > "$D/m.log" 2>&1; then red "mutant survived: $what"; fi
	grep -q 'BUILD FAILED\|INPUT MISSING' "$D/m.log" && { cat "$D/m.log"; red "mutant did not reach the test: $what"; }
	k=$((k + 1)); echo "$N: noticed: $what ($(grep -m1 -E 'RED|FAIL|unresolved' "$D/m.log" | cut -c1-110))"
done <<'MUT'
an exported function without a body (openimp #1166, #1600, #1601)|<end>|extern void flow_gone(void); void *flow_ref(void) { return flow_gone; } EXPORT_SYMBOL(flow_ref);
MUT
# a module that forgets one give-back call: the call has no effect
for c in free_irq kfree misc_deregister platform_driver_unregister __release_region; do
	if python3 "$H/load.py" "$soc" "$D/k" "$H/params_$soc.txt" --drop "$c" > "$D/m.log" 2>&1; then red "mutant survived: $c not called"; fi
	grep -q 'RED load' "$D/m.log" || { cat "$D/m.log"; red "mutant did not reach the test: $c"; }
	k=$((k + 1))
done
echo "$N: $k planted faults noticed"
