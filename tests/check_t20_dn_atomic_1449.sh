#!/bin/sh
# check_t20_dn_atomic_1449.sh [driver/t20]   (Lu-Fi/openimp #1449)
# The T10/T20 day/night table switch runs with local IRQs off (local_irq_save(dn_flags), vendor
# runs it from the frame-end IRQ: tx-isp-t20.ko apical_isp_day_or_night_s_ctrl_internal 0x9d78
# makes no allocation).  Nothing between local_irq_save(dn_flags) and local_irq_restore(dn_flags)
# may sleep, and the file-local helpers it calls must not allocate with GFP_KERNEL.
d=${1:-$(dirname "$0")/../driver/t20}
f=$d/sdk/source/apical-isp/tx-isp-core-tuning.c
[ -f "$f" ] || { echo "usage: $0 [driver/t20]" >&2; exit 2; }
fail=0
reg=$(awk '/local_irq_save\(dn_flags\);/{p=1} p{print} /local_irq_restore\(dn_flags\);/{if(p)exit}' "$f")
[ -n "$reg" ] || { echo "check_t20_dn_atomic_1449: irq-off region not found"; exit 1; }
echo "$reg" | grep -q 'local_irq_restore(dn_flags);' || { echo "check_t20_dn_atomic_1449: region not closed"; exit 1; }
bad=$(echo "$reg" | grep -nE 'GFP_KERNEL|vmalloc|vzalloc|mutex_lock|msleep|usleep_range|schedule|copy_(from|to)_user|wait_event|wait_for_completion|down\(|kmalloc\(|kzalloc\(' )
[ -n "$bad" ] && { echo "check_t20_dn_atomic_1449: sleeping call in the irq-off day/night region:"; echo "$bad"; fail=1; }
# every static helper of this file called in the region: no GFP_KERNEL inside, or the call passes GFP_ATOMIC
for fn in $(echo "$reg" | grep -oE '\b(apical_isp|t2x|tx_isp)_[a-z0-9_]+\(' | tr -d '(' | sort -u); do
	body=$(awk -v f="$fn" '$0 ~ "^static [a-z_ ]*[ *]" f "\\(" {p=1} p {print} p && /^}/ {exit}' "$f")
	[ -n "$body" ] || continue
	if echo "$body" | grep -qE 'GFP_KERNEL|mutex_lock|msleep|vmalloc'; then
		echo "check_t20_dn_atomic_1449: $fn (called with IRQs off) may sleep"; fail=1
	fi
	if echo "$body" | grep -qE 'kmalloc\(|kzalloc\(' && ! echo "$reg" | grep -q "$fn(.*GFP_ATOMIC"; then
		echo "check_t20_dn_atomic_1449: $fn allocates but the irq-off call does not pass GFP_ATOMIC"; fail=1
	fi
done
[ $fail -eq 0 ] && echo "check_t20_dn_atomic_1449: OK"
exit $fail
