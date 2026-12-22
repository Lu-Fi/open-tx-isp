#!/bin/sh
# check_t20_7x_glue_1598.sh [--mutate] [7.x/isp/t20/platform.c]   (Lu-Fi/openimp #1598)
# Guards for the T10/T20 7.x ISP glue in ingenic-sdk (driver/t20/sdk/platform.c includes it):
#  1. the child platform devices are created per probe with platform_device_register_full()
#     (a released static struct platform_device must not be registered again: glue unbind/bind);
#     no static struct platform_device object, no platform_device_register(&...);
#  2. remove() and the probe error path unregister them;
#  3. every MEM resource ends inclusive: .end = <IOBASE> + <size> - 1 (as 7.x/isp/t30/platform.c).
# The pinned external/ingenic-sdk has no 7.x tree: then the guard SKIPs (pass a file or set
# SDK_7X=<ingenic-sdk checkout>). --mutate: every guard must fail on a mutant of the fixed file.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
f=${1:-${SDK_7X:-$(dirname "$0")/../external/ingenic-sdk}/7.x/isp/t20/platform.c}
[ -f "$f" ] || { echo "check_t20_7x_glue_1598: SKIP (no $f)"; exit 0; }

body() { awk -v s="$2" 'index($0, s) == 1 {p = 1} p {print} p && /^}/ {exit}' "$1"; }

check() {
	F=$1; r=0
	grep -Eq '^static (const )?struct platform_device [A-Za-z_0-9]+ *(\[|=)' "$F" &&
		{ echo "FAIL 1598: static struct platform_device object"; r=1; }
	grep -Eq 'platform_device_register *\(' "$F" &&
		{ echo "FAIL 1598: platform_device_register() on a static device"; r=1; }
	body "$F" 'static int tx_isp_glue_probe(' | grep -q 'platform_device_register_full(' ||
		{ echo "FAIL 1598: probe does not use platform_device_register_full()"; r=1; }
	p=$(body "$F" 'static int tx_isp_glue_probe(')
	echo "$p" | awk '/platform_device_register_full\(/{g=NR} g && NR > g && /tx_isp_unregister_pdevs\(\);/{u=1} END{exit !u}' ||
		{ echo "FAIL 1598: probe error path does not unregister"; r=1; }
	body "$F" 'static void tx_isp_glue_remove(' | grep -q 'tx_isp_unregister_pdevs();' ||
		{ echo "FAIL 1598: remove does not unregister"; r=1; }
	body "$F" 'static void tx_isp_unregister_pdevs(' | grep -q 'platform_device_unregister(' ||
		{ echo "FAIL 1598: tx_isp_unregister_pdevs does not unregister"; r=1; }
	n=$(grep -Ec '\.end *= *[A-Z_]+_IOBASE' "$F")
	[ "$n" -ge 4 ] || { echo "FAIL 1598: expected 4 MEM resources, found $n"; r=1; }
	grep -E '\.end *= *[A-Z_]+_IOBASE' "$F" | grep -Ev '\+ *0x[0-9a-fA-F]+ *- *1 *,' | grep -q . &&
		{ echo "FAIL 1598: MEM resource end not inclusive (base + size - 1)"; r=1; }
	return $r
}

check "$f" || exit 1
[ $mut = 1 ] || { echo "check_t20_7x_glue_1598: OK"; exit 0; }

T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
k=0
m() { k=$((k + 1)); sed "$1" "$f" >"$T/m.c"; cmp -s "$f" "$T/m.c" && { echo "MUTANT $k did not apply: $1"; exit 1; }
	check "$T/m.c" >/dev/null && { echo "MUTANT $k survived: $1"; exit 1; }; }
m '0,/_IOBASE + 0x10000 - 1,/s//_IOBASE + 0x10000,/'
m 's/platform_device_register_full(&info)/platform_device_register(\&info)/'
m '/^static void tx_isp_glue_remove(/,/^}/{/tx_isp_unregister_pdevs();/d}'
m '/^static int tx_isp_glue_probe(/,/^}/{/tx_isp_unregister_pdevs();/d}'
m '/^static void tx_isp_unregister_pdevs(/,/^}/{/platform_device_unregister(/d}'
m 's/^static struct platform_device \*tx_isp_pdevs\[/static struct platform_device tx_isp_pdevs[/'
echo "check_t20_7x_glue_1598: OK ($k mutants killed)"
