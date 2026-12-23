#!/bin/sh
# check_t23_get_iface_539.sh [repo root]   (Lu-Fi/openimp #539)
# T23 private_get_driver_interface (stock tx-isp-t23.ko 8237acb1 0x1b0) is readable C and vendor-equal:
# 1. source guard: no goto lift, both guard words are compared (word 0 with &printk, word +480 with word 0);
# 2. with T23_OEM_KO + T23_CORE_O (+ unicorn): tools/ko_emu/oracle_t23_get_iface.py (each side gets its own
#    &printk in the table, 1000 cases).
root=${1:-$(dirname "$0")/..}; f=$root/driver/t23/tx_isp_t23_core.c
[ -f "$f" ] || { echo "usage: $0 [repo root]" >&2; exit 2; }
b=$(sed -n '/^int32_t private_get_driver_interface(uintptr_t slot)$/,/^}$/p' "$f")
[ -n "$b" ] || { echo "check_t23_get_iface_539: private_get_driver_interface not found"; exit 1; }
echo "$b" | grep -q 'goto ' && { echo "check_t23_get_iface_539: goto lift is back"; exit 1; }
echo "$b" | grep -q 'flags0 == (uint32_t)(uintptr_t)&printk && flags1 == flags0' ||
	{ echo "check_t23_get_iface_539: guard words not compared like stock"; exit 1; }
echo "check_t23_get_iface_539: source ok"
if [ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_CORE_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	python3 "$root/tools/ko_emu/oracle_t23_get_iface.py" "$T23_OEM_KO" "$T23_CORE_O" --n "${N:-1000}" ||
		{ echo "check_t23_get_iface_539: oracle FAIL"; exit 1; }
else
	echo "check_t23_get_iface_539: oracle SKIP (T23_OEM_KO / T23_CORE_O / unicorn missing)"
	[ -z "${T23_ORACLE_STRICT:-}" ] || exit 1
fi
