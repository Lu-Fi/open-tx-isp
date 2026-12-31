#!/bin/sh
# check_t41_k7_compat_2652.sh [driver/t41] [--mutate]   (openimp #2652)
# T41 on kernel 7.x: the compat layer must stay out of the 4.4.94 module, and the 4.4 gfp numbers of the driver
# (0x24000c0 = GFP_KERNEL there) must become 7.x flags. Taken as numbers they are allocations without reclaim and
# "Unexpected gfp" warnings (first camera boot, 2026-12-31).
d=${1:-$(dirname "$0")/../driver/t41}; n=check_t41_k7_compat_2652
if [ "$2" = --mutate ]; then
	sh "$0" "$d" >/dev/null 2>&1 || { echo "$n: unmutated source fails"; exit 1; }
	rc=0; c=0
	for mut in 'tx_isp_t41_kernel_compat.h:s/GFP_KERNEL : GFP_ATOMIC/GFP_ATOMIC : GFP_KERNEL/' \
		   'tx_isp_t41_kernel_compat.h:s/return IS_ERR(client) ? NULL : client;/return client;/' \
		   'tx_isp_t41_kernel_compat.h:s/0x00008000U/0x00000100U/' \
		   'tx_isp_t41_kernel_compat.h:s/ kmalloc(size, t41_compat_gfp(flags))/ kmalloc(size, flags)/' \
		   'Kbuild:s/^ifneq ($(filter-out 2 3 4 5 6,$(VERSION)),)/ifneq ($(VERSION),)/' \
		   'tx_isp_t41_recovered.c:s/^static DECLARE_WORK(main_fs_work, t41_main_fs_work_timed);/static unsigned char main_fs_work[28] = {\n    0xe0, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00,\n};/' \
		   'tx_isp_t41_recovered.c:s/((struct file \*)(uintptr_t)filp)->private_data;/((struct t41_release_file *)(uintptr_t)filp)->private_data;/' \
		   'tx_isp_t41_recovered.c:s/= __kmalloc(size, flags)/= kmalloc(size, flags)/'; do
		m=$(mktemp -d); cp "$d/Kbuild" "$d/tx_isp_t41_kernel_compat.h" "$d/tx_isp_t41_recovered.c" "$m/"; c=$((c + 1))
		sed -i "${mut#*:}" "$m/${mut%%:*}"
		if cmp -s "$m/${mut%%:*}" "$d/${mut%%:*}"; then echo "$n: mutant does not apply: $mut"; rc=1
		elif sh "$0" "$m" >/dev/null 2>&1; then echo "$n: mutant not caught: $mut"; rc=1; fi
		rm -rf "$m"
	done
	[ $rc = 0 ] && echo "$n: $c mutants caught"; exit $rc
fi
fail() { echo "$n: $1"; exit 1; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
# objects of both kernels, from the real Kbuild
for v in 4 7; do
	printf 'src := .\nVERSION := %s\nCONFIG_VIDEOBUF2_DMA_CONTIG := m\nCONFIG_TX_ISP_T41_V4L2 := y\ninclude %s/Kbuild\nall:\n\t@echo $(tx-isp-t41-objs) $(tx-isp-t41-y)\n' \
		"$v" "$(cd "$d" && pwd)" > "$t/mk"
	make -s -f "$t/mk" all > "$t/o$v" 2>/dev/null || fail "Kbuild does not parse"
done
grep -Eq 'compat|v4l2' "$t/o4" && fail "7.x objects in the 4.4 module"
grep -q 'tx_isp_t41_compat.o' "$t/o7" && grep -q 'tx_isp_t41_v4l2_sensor.o' "$t/o7" || fail "7.x objects missing"
grep -q 'void \*p = __kmalloc(size, flags);' "$d/tx_isp_t41_recovered.c" || fail "private_kmalloc passes 4.4 gfp numbers on"
grep -q 'define __kmalloc(size, flags) kmalloc(size, t41_compat_gfp(flags))' "$d/tx_isp_t41_kernel_compat.h" || fail "kmalloc without the gfp translation"
# 7.x returns an error pointer where 4.4 returns NULL: the compat layer turns it into NULL, the driver keeps the 4.4 test
grep -q 'return IS_ERR(client) ? NULL : client;' "$d/tx_isp_t41_kernel_compat.h" &&
	grep -q 'define i2c_new_device(adap, info) t41_compat_i2c_new_device(adap, info)' "$d/tx_isp_t41_kernel_compat.h" ||
	fail "i2c_new_device can return an error pointer"
# a work_struct as the vendor's bytes (data = 0xffffffe0, then an empty list) is disabled for good on 7.x: the AE never
# reached the sensor (exposure and gain stayed at the values of the init table)
python3 -I - "$d/tx_isp_t41_recovered.c" <<'P' || fail "work_struct as raw 4.4 bytes, or main_fs_work not a DECLARE_WORK"
import re, sys
s = open(sys.argv[1], encoding='latin-1').read()
raw = re.findall(r'(\w+)\[\d+\] = \{\s*0xe0, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00,', s)
sys.exit(bool(raw) or '\nstatic DECLARE_WORK(main_fs_work, t41_main_fs_work_timed);\n' not in s)
P
# struct file has another layout on 7.x: a copy of the 4.4 offsets read private_data as NULL, no close of /dev/tx-isp counted,
# and after a killed streamer no new one could add the sensor
python3 -I - "$d/tx_isp_t41_recovered.c" <<'P' || fail "tx_isp_release does not take private_data from the kernel's struct file"
import re, sys
s = open(sys.argv[1], encoding='latin-1').read()
b = re.search(r'\nint32_t tx_isp_release\(uint32_t inode, uintptr_t filp\)\n\{.*?\n\}', s, re.S).group(0)
sys.exit('miscdev = ((struct file *)(uintptr_t)filp)->private_data;' not in b)
P
{
	printf '#include <stdint.h>\ntypedef uint32_t u32; typedef uint32_t gfp_t;\n#define __force\n'
	printf '#define GFP_KERNEL 0xcc0u\n#define GFP_ATOMIC 0x820u\n#define __GFP_ZERO 0x100u\n'
	awk '/^static inline gfp_t t41_compat_gfp/{on=1} on{print} on&&/^}/{exit}' "$d/tx_isp_t41_kernel_compat.h"
	printf 'int main(void){return !(t41_compat_gfp(0x24000c0)==GFP_KERNEL && t41_compat_gfp(0x24080c0)==(GFP_KERNEL|__GFP_ZERO) &&\n'
	printf ' t41_compat_gfp(0x2080020)==GFP_ATOMIC && t41_compat_gfp(GFP_KERNEL)==GFP_KERNEL && t41_compat_gfp(GFP_KERNEL|__GFP_ZERO)==(GFP_KERNEL|__GFP_ZERO));}\n'
} > "$t/g.c"
${HOSTCC:-cc} -Wall -Werror -o "$t/g" "$t/g.c" && "$t/g" || fail "gfp translation"
echo "$n: OK"
