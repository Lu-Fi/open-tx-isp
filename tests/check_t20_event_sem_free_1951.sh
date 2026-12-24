#!/bin/sh
# openimp #1951 (B-07): the T10/T20 firmware event semaphore object (kmalloc in init_semaphore, kept across core
# inits by apical_fw_init) is freed at module exit, after platform_driver_unregister (no IRQ handler, no open
# file left).  Source guard (stock leaks 16 bytes per insmod / rmmod); --mutate drops / reorders the call.
set -e
d=$(cd "$(dirname "$0")" && pwd)
DEV=$d/../driver/t20/sdk/source/tx-isp-device.c
FW=$d/../driver/t20/tx_isp_t20_firmware.c
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
check() { # device.c firmware.c
	awk '/^static void tx_isp_exit\(void\)/{f=1} f{print} f&&/^}/{exit}' "$1" > "$w/exit.c"
	awk '/^void tx_isp_t20_fw_free_event_sem\(void\)/{f=1} f{print} f&&/^}/{exit}' "$2" > "$w/free.c"
	u=$(grep -n 'platform_driver_unregister(&tx_isp_driver);' "$w/exit.c" | cut -d: -f1)
	c=$(grep -n 'tx_isp_t20_fw_free_event_sem();' "$w/exit.c" | cut -d: -f1)
	[ -n "$u" ] && [ -n "$c" ] && [ "$c" -gt "$u" ] || { echo "FAIL: tx_isp_exit does not free the event semaphore after the unregister"; return 1; }
	grep -q 'if (\*event_sem)' "$w/free.c" && grep -q 'destroy_semaphore((uintptr_t)event_sem);' "$w/free.c" ||
		{ echo "FAIL: tx_isp_t20_fw_free_event_sem does not destroy a set semaphore"; return 1; }
}
check "$DEV" "$FW"
echo "check_t20_event_sem_free_1951: ok"
if [ "$1" = "--mutate" ]; then
	n=0
	mut() { # name, file to mutate (dev|fw), sed expression
		if [ "$2" = dev ]; then sed -e "$3" "$DEV" > "$w/m.c"; o=$DEV; else sed -e "$3" "$FW" > "$w/m.c"; o=$FW; fi
		cmp -s "$o" "$w/m.c" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if [ "$2" = dev ]; then a="$w/m.c"; b=$FW; else a=$DEV; b="$w/m.c"; fi
		if check "$a" "$b" > /dev/null 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		n=$((n + 1))
	}
	mut no_call dev '/^	tx_isp_t20_fw_free_event_sem();/d'
	mut before_unregister dev '/^	platform_driver_unregister(&tx_isp_driver);$/{h;d}; /^	tx_isp_t20_fw_free_event_sem();/{G}'
	mut no_destroy fw 's/^		destroy_semaphore((uintptr_t)event_sem);/		;/'
	echo "check_t20_event_sem_free_1951: $n mutants die"
fi
