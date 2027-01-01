#!/bin/sh
# check_t10_k7_1616.sh [--mutate] [driver]   (Lu-Fi/openimp #1616)
# T10 on Linux 7.x from the same sources as the 3.10 build (native, no firmware patch set):
#  - driver/t10/Kbuild builds the T20 7.x platform layer on VERSION >= 5 (sdk/platform.o,
#    sdk/jz-proc.o, tx_isp_t10_bridge.o, CONFIG_SOC_T10 + TX_ISP_T20_K7, the 7.x API map
#    driver/t20/tx_isp_t20_osdep.h, the SDK's 7.x T20 tree) and keeps the 3.10 include
#    lines in the else branch only; the 7.x-only units build without -w like the T20.
#  - the T10 7.x units are thin wrappers of the T20 ones.
#  - the V4L2 bridge takes the vendor apply delays of the jxh42 (Ingenic SDK
#    sensor/t10/jxh42.c sensor_attr: integration 2, again 1, dgain 1).
# --mutate: every guard must fail on a mutant of the fixed source.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t10/Kbuild" ] && [ -f "$d/t20/tx_isp_t20_bridge.c" ] || { echo "usage: $0 [--mutate] [driver]" >&2; exit 2; }

check() {
	D=$1; f=0; KB=$D/t10/Kbuild; V=$D/t20/tx_isp_t20_bridge.c
	# the 7.x block: from the VERSION test to its else
	k7=$(awk '/^ifeq \(\$\(shell \[ \$\(VERSION\) -ge 5 \] && echo y\),y\)/{p=1} p && /^else$/{exit} p' $KB)
	o310=$(awk '/^ifeq \(\$\(shell \[ \$\(VERSION\) -ge 5 \]/{p=1} p && /^else$/{e=1; next} e && /^endif$/{exit} e' $KB)
	[ -n "$k7" ] || { echo "FAIL 1616: driver/t10/Kbuild has no 7.x block"; f=1; }
	for u in sdk/platform.o sdk/jz-proc.o tx_isp_t10_bridge.o; do
		echo "$k7" | grep -q "^	$u" || { echo "FAIL 1616: 7.x block does not link $u"; f=1; }
	done
	echo "$k7" | grep -q '^ccflags-y += -DCONFIG_SOC_T10 -DTX_ISP_T20_K7$' || { echo "FAIL 1616: 7.x block lacks CONFIG_SOC_T10/TX_ISP_T20_K7"; f=1; }
	echo "$k7" | grep -q '^ccflags-y += -include $(src)/../t20/tx_isp_t20_osdep.h$' || { echo "FAIL 1616: 7.x block lacks the 7.x API map"; f=1; }
	echo "$k7" | grep -q '/external/ingenic-sdk/7.x$' || { echo "FAIL 1616: 7.x block does not use the SDK's 7.x tree"; f=1; }
	echo "$k7" | grep -q '3.10.14' && { echo "FAIL 1616: 7.x block includes a 3.10.14 SDK path"; f=1; }
	echo "$k7" | grep -q '^CFLAGS_REMOVE_tx_isp_t10_bridge.o += -w$' && echo "$k7" | grep -q '^CFLAGS_REMOVE_sdk/platform.o += -w$' ||
		{ echo "FAIL 1616: 7.x-only units build with -w"; f=1; }
	for p in include isp/t10 isp/t10/apical-isp isp/t10/include sensor-src/include; do
		case $p in include) q='external/ingenic-sdk/include$';; *) q="external/ingenic-sdk/3.10.14/$p\$";; esac
		echo "$o310" | grep -q "$q" || { echo "FAIL 1616: 3.10 branch lost the $p include"; f=1; }
	done
	grep -q '^#include "../../t20/sdk/platform.c"$' $D/t10/sdk/platform.c 2>/dev/null || { echo "FAIL 1616: t10 sdk/platform.c is not the T20 unit"; f=1; }
	grep -q '^#include "../../t20/sdk/jz-proc.c"$' $D/t10/sdk/jz-proc.c 2>/dev/null || { echo "FAIL 1616: t10 sdk/jz-proc.c is not the T20 unit"; f=1; }
	grep -q '^#include "../t20/tx_isp_t20_bridge.c"$' $D/t10/tx_isp_t10_bridge.c 2>/dev/null || { echo "FAIL 1616: tx_isp_t10_bridge.c is not the T20 bridge"; f=1; }
	grep -q '^	{ "jxh42", 2, 1, 1 },$' $V || { echo "FAIL 1616: bridge lacks the jxh42 vendor delays 2/1/1"; f=1; }
	awk '/^static int tx_isp_t20_v4l2_fill_attr/{p=1} p && /tx_isp_t20_v4l2_fill_delays\(attr\);/{ok=1} p && /^}/{exit} END{exit !ok}' $V ||
		{ echo "FAIL 1616: fill_attr does not take the per-sensor delays"; f=1; }
	awk '/^static void tx_isp_t20_v4l2_fill_delays/{p=1} p && /strcmp\(attr->name, tx_isp_t20_v4l2_delays\[i\].name\)/{ok=1} p && /^}/{exit} END{exit !ok}' $V ||
		{ echo "FAIL 1616: fill_delays does not match the sensor name"; f=1; }
	return $f
}

if [ $mut = 0 ]; then
	check "$d" && echo "check_t10_k7_1616: OK"; exit $?
fi
check "$d" >/dev/null || { check "$d"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
n=0
mutant() { # $1 file below driver/, $2 sed script, $3 name
	n=$((n + 1)); rm -rf "$T/m"; mkdir -p "$T/m/t10/sdk" "$T/m/t20"
	cp -a "$d/t10/Kbuild" "$d/t10/tx_isp_t10_bridge.c" "$T/m/t10/"
	cp -a "$d/t10/sdk/platform.c" "$d/t10/sdk/jz-proc.c" "$T/m/t10/sdk/"
	cp -a "$d/t20/tx_isp_t20_bridge.c" "$T/m/t20/"
	sed "$2" "$d/$1" > "$T/m/$1"
	cmp -s "$d/$1" "$T/m/$1" && { echo "mutant $n ($3): pattern stale"; exit 1; }
	check "$T/m" >/dev/null && { echo "mutant $n ($3) survived"; exit 1; }
	return 0
}
mutant t10/Kbuild '/^	sdk\/platform.o \\$/d' "no platform unit"
mutant t10/Kbuild '/^	tx_isp_t10_bridge.o$/d' "no bridge"
mutant t10/Kbuild 's/-DCONFIG_SOC_T10 -DTX_ISP_T20_K7/-DTX_ISP_T20_K7/' "no CONFIG_SOC_T10"
mutant t10/Kbuild '/-include $(src)\/..\/t20\/tx_isp_t20_osdep.h/d' "no API map"
mutant t10/Kbuild 's|^TX_ISP_T10_SDK := $(src)/../../external/ingenic-sdk/7.x|TX_ISP_T10_SDK := $(src)/../../external/ingenic-sdk/3.10.14|' "3.10 SDK on 7.x"
mutant t10/Kbuild '/^CFLAGS_REMOVE_sdk\/platform.o += -w$/d' "platform with -w"
mutant t10/Kbuild '/^else$/,/^endif$/{/3.10.14\/isp\/t10\/include$/d}' "3.10 include lost"
mutant t10/sdk/platform.c 's|t20/sdk/platform.c|t20/sdk/log.c|' "platform wrapper"
mutant t10/tx_isp_t10_bridge.c 's|tx_isp_t20_bridge.c|tx_isp_t20_bridge.h|' "bridge wrapper"
mutant t20/tx_isp_t20_bridge.c 's/{ "jxh42", 2, 1, 1 },/{ "jxh42", 2, 2, 0 },/' "jxh42 delays"
mutant t20/tx_isp_t20_bridge.c 's/^\ttx_isp_t20_v4l2_fill_delays(attr);/\t;/' "delays not used"
mutant t20/tx_isp_t20_bridge.c 's/strcmp(attr->name, tx_isp_t20_v4l2_delays\[i\].name)/strcmp(attr->name, "x")/' "name not matched"
echo "check_t10_k7_1616: OK ($n mutants caught)"
