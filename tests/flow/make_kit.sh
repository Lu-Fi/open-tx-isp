#!/bin/sh
# make_kit.sh OUT KERNELTREE HOSTDIR STOCK.ko SENSOR.ko TUNING.bin: everything the flow tests need from outside the
# repository, as one directory that can be copied to another machine (<SOC>_FLOW_KIT=OUT).  Not part of the repository.
#   linux/   the built kernel tree without its objects: enough to build a module with the kernel's own Kbuild and modpost
#   host/    the C part of the cross toolchain        stock.ko, sensor.ko, sensor.bin   vendor ISP module, sensor driver, tuning
# KERNELTREE = build/linux-* of a thingino build, HOSTDIR = its toolchain (host/ or an SDK directory), SENSOR.ko from the
# same kernel.  NIGHT=file: tuning for the night (T32 has two files).  STOCK_SENSOR=file STOCK_OFFS=file: sensor driver and structure
# offsets (offs.c) for a stock module that was built for another kernel than the one we ship with (T32: 4.4.94).
# KERNEL_OBJS="a.o b.o": object files of KERNELTREE that run in the emulator with the module (T10 / T20: the V4L2 core, the platform
# devices), as kernel.o.  SOURCES in the kit names where each part came from.
set -eu
[ $# = 6 ] || { sed -n 2,12p "$0"; exit 2; }
out=$1; k=$2; h=$3
for f in "$k/Module.symvers" "$k/scripts/mod/modpost" "$h/bin/mipsel-linux-gcc" "$4" "$5" "$6"; do [ -s "$f" ] || { echo "make_kit: missing: $f" >&2; exit 2; }; done
rm -rf "$out"; mkdir -p "$out/linux/arch" "$out/host"
x="--exclude=*.o --exclude=*.ko --exclude=*.a --exclude=.*.cmd --exclude=/boot"
# shellcheck disable=SC2086
{
	rsync -a $x "$k/.config" "$k/Module.symvers" "$k/Makefile" "$k/Kbuild" "$k/Kconfig" "$k/include" "$k/scripts" "$out/linux/"
	rsync -a "$k/arch/Kconfig" "$out/linux/arch/"
	rsync -a $x --exclude='*.c' --exclude='*.dts*' --exclude='*_defconfig' --exclude=vmlinux* "$k/arch/mips" "$out/linux/arch/"
	rsync -a --exclude='cc1plus' --exclude='lto*' --exclude='g++*' --exclude='*.a' --exclude='*.so*' --exclude='sysroot' --exclude='c++' \
		--exclude='*gdb*' --exclude='plugin' --include='/bin/' --include='/bin/mipsel-*' --include='/bin/toolchain-wrapper' --exclude='/bin/*' \
		--include='/mipsel-*' --include='/libexec' --include='/libexec/gcc' --exclude='/libexec/*' --include='/lib' --include='/lib/gcc' --exclude='/lib/*' --exclude='/*' "$h/" "$out/host/"
	find "$h/" -maxdepth 4 -name sysroot -type d | sed "s|^$h/||" | (cd "$out/host" && xargs -r mkdir -p)
}
install -m 644 "$4" "$out/stock.ko"; install -m 644 "$5" "$out/sensor.ko"; install -m 644 "$6" "$out/sensor.bin"
[ -z "${NIGHT:-}" ] || cp "$NIGHT" "$out/sensor-night.bin"
[ -z "${STOCK_OFFS:-}" ] || { cp "$STOCK_OFFS" "$out/stock-offs.txt"; cp "$STOCK_SENSOR" "$out/stock-sensor.ko"; }
# shellcheck disable=SC2086
[ -z "${KERNEL_OBJS:-}" ] || (cd "$k" && "$h/bin/mipsel-linux-ld" -r -o "$out/kernel.o" $KERNEL_OBJS)
printf 'linux %s\nhost %s\nstock.ko %s\nsensor.ko %s\nsensor.bin %s\n' "$k" "$h" "$4" "$5" "$6" > "$out/SOURCES"
printf 'sensor-night.bin %s\nstock-offs.txt %s\nstock-sensor.ko %s\n' "${NIGHT:--}" "${STOCK_OFFS:--}" "${STOCK_SENSOR:--}" >> "$out/SOURCES"
du -sh "$out"
