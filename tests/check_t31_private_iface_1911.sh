#!/bin/sh
# check_t31_private_iface_1911.sh [--mutate]   (openimp #1911)
# T31 private_driver_get_interface and private_i2c_get_clientdata against stock tx-isp-t31.ko (0x9738, 0x967c).
# Stock keeps the kernel's jz_driver_common_interfaces table in a module pointer: private_driver_get_interface fills
# it and returns 0 when it is set, else -1; every private_* wrapper then jumps through the table (clientdata: +216).
# Ours: private_driver_get_interface is stock-equal on a kernel with the table (< 5.0) and returns 0 on a kernel
# without one; the wrappers call the kernel function directly (docs/BEYOND_VENDOR.md), which is why the automatic
# oracle reports private_i2c_get_clientdata as a DEVIATION (stock faults on its unset table in the harness, ours
# returns): tests/hand_oracle_allow.tsv names this guard.  Source guard on driver/t31/tx_isp_core.c, --mutate: every
# source mutant must fail.  No temporary files, no vendor input.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T31_DIR:-$H/../driver/t31}/tx_isp_core.c
n=check_t31_private_iface_1911
[ -r "$f" ] || { echo "$n: $f not readable"; exit 1; }
src() {
	body=$(awk '/^int32_t private_driver_get_interface\(void\)$/{p=1} /^void \*private_i2c_get_clientdata\(const struct i2c_client \*client\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "$n: functions not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "$n: $what"; r=1; }
	done <<'LIST'
1@the module table pointer is not filled (a local copy hides it)@    int logged = private_get_driver_interface(&pfaces);
0@a local table pointer shadows the module one@struct jz_driver_common_interfaces *pfaces
1@result is not 0 / -1 by the table pointer@    return pfaces ? 0 : -1;
1@table-less kernels must get 0@    return 0;   /* this kernel has no interface table; the private_* wrappers call the kernel directly */
1@the kernel version switch is gone@#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 0, 0)
1@clientdata does not come from the kernel accessor@    return i2c_get_clientdata(client);
LIST
	return $r
}
src < "$f" || exit 1
echo "$n: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "$n: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "$n: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/    int logged = private_get_driver_interface(\&pfaces);/    struct jz_driver_common_interfaces *pfaces = NULL; int logged = private_get_driver_interface(\&pfaces);/
s/    return pfaces ? 0 : -1;/    return logged;/
s/    return pfaces ? 0 : -1;/    return pfaces ? -1 : 0;/
s/    return 0;   \/\* this kernel has no interface table/    return -1;   \/* this kernel has no interface table/
s/    return i2c_get_clientdata(client);/    return NULL;/
MUT
	echo "$n: $k/$k source mutations killed"
fi
