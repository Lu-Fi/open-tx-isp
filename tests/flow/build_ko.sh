#!/bin/sh
# build_ko.sh SOC OUTDIR [DRIVERDIR]: build tx-isp-<soc> with the kernel's own Kbuild, the way package/open-tx-isp does.
# Results in OUTDIR: tx-isp.ko (what ships: gc-sections, no local symbols), tx-isp.o (same objects before the final
# link, all symbols), Module.symvers of the kernel.  DRIVERDIR = another driver/ tree (old code, mutant).
# Kernel tree + toolchain: <SOC>_FLOW_KIT (make_kit.sh), else <SOC>_KBUILD_CMD (a Kbuild .cmd file of a thingino build)
# or <SOC>_KCC (KDIR= / HOSTBIN= lines).
# Exit 0 built, 1 build error, 2 input missing.  Missing input is never a pass.
set -u
soc=${1:?soc}; out=${2:?outdir}; H=$(cd "$(dirname "$0")" && pwd); drv=${3:-$H/../../driver}
U=$(echo "$soc" | tr a-z A-Z)
eval "kit=\${${U}_FLOW_KIT:-} cmd=\${${U}_KBUILD_CMD:-} kcc=\${${U}_KCC:-} kdir=\${${U}_KDIR:-} hb=\${${U}_HOSTBIN:-}"
[ -n "$kit" ] && kdir=$kit/linux hb=$kit/host/bin
if [ -z "$kdir" ] && [ -r "$kcc" ]; then
	kdir=$(sed -n "s/^KDIR='\([^']*\)'.*/\1/p" "$kcc"); hb=$(sed -n "s/.*HOSTBIN='\([^']*\)'.*/\1/p" "$kcc")
fi
if [ -z "$kdir" ] && [ -r "$cmd" ]; then
	kdir=$(head -1 "$cmd" | grep -o '/[^ ]*/build/linux-[^/ ]*' | head -1)
	hb=$(dirname "$(head -1 "$cmd" | sed 's/^cmd_[^:]*:= //' | awk '{print $1}')")
fi
bad() { echo "build_ko: INPUT MISSING: $*" >&2; exit 2; }
[ -n "$kdir" ] || bad "${U}_FLOW_KIT (kernel tree and compiler for $soc, see make_kit.sh)"
[ -s "$kdir/Module.symvers" ] || bad "$kdir/Module.symvers"
[ -x "$kdir/scripts/mod/modpost" ] || bad "$kdir/scripts/mod/modpost"
[ -x "$hb/mipsel-linux-gcc" ] || bad "$hb/mipsel-linux-gcc"
mkdir -p "$out" && out=$(cd "$out" && pwd) || exit 2
rm -rf "$out/b"; mkdir "$out/b"; cp -r "$drv" "$out/b/driver"
ln -s "$(cd "$H/../.." && pwd)/external" "$out/b/external"; ln -s "$(cd "$H/.." && pwd)" "$out/b/tests"
find "$out/b/driver" \( -name '*.o' -o -name '*.ko' -o -name '*.cmd' -o -name '*.mod.c' \) -exec rm -f {} +
# shellcheck disable=SC2086
PATH=$hb:$PATH make -C "$kdir" M="$out/b/driver/$soc" ARCH=mips CROSS_COMPILE="$hb/mipsel-linux-" SOC="$soc" \
	OTX_BUILD_ID=test ${FLOW_KOPTS:-} -j"${FLOW_JOBS:-4}" modules > "$out/build.log" 2>&1 ||
	{ grep -E 'error|Error' "$out/build.log" | head -8; echo "build_ko: $soc BUILD FAILED ($out/build.log)"; exit 1; }
cp "$out/b/driver/$soc/tx-isp-$soc.ko" "$out/tx-isp.ko" && cp "$out/b/driver/$soc/tx-isp-$soc.o" "$out/tx-isp.o" &&
	cp "$kdir/Module.symvers" "$out/Module.symvers" || { echo "build_ko: $soc made no module"; exit 1; }
echo "$hb/mipsel-linux-" > "$out/cross"
# the kernel hands its functions to the stock T23 / T31 module as one structure: offset of each member
tab=; case $soc in t21|t23|t31) tab=1 ;; esac
mkdir "$out/b/o"; x=$kdir/arch/mips/xburst/soc-$soc/include/mach/txx-funcs.h; : > "$out/b/o/common.h"
[ -z "$tab" ] || sed -n '/^struct jz_driver_common_interfaces {/,/^};/s/^\t[^(]*(\*\([a-z0-9_]*\))(.*/F(jz_driver_common_interfaces, \1);/p; s/^\tunsigned int \(flags_[01]\);.*/F(jz_driver_common_interfaces, \1);/p' "$x" > "$out/b/o/common.h"
cp "$H/offs.c" "$out/b/o/" && { echo 'obj-m := offs.o'; [ -z "$tab" ] || echo 'ccflags-y := -DFLOW_COMMON'; } > "$out/b/o/Kbuild"
PATH=$hb:$PATH make -C "$kdir" M="$out/b/o" ARCH=mips CROSS_COMPILE="$hb/mipsel-linux-" KCFLAGS=-w offs.s >> "$out/build.log" 2>&1
sed -n 's/^@@//p' "$out/b/o/offs.s" > "$out/offs.txt"
[ "$(wc -l < "$out/offs.txt")" -gt 30 ] || { echo "build_ko: $soc: no kernel structure offsets ($out/build.log)"; exit 1; }
rm -rf "$out/b"
