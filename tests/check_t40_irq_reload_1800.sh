#!/bin/sh
# check_t40_irq_reload_1800.sh [driver/t40]   (Lu-Fi/openimp#1800)
# Reload of the T40 ko oopsed in IRQ context (BadVA 0x40028 in ispcore_interrupt_service_routine,
# QEMU 3/3): tx_isp_request_irq enabled the line before the subdev registers were mapped, so a status
# latched by the previous load fired into the ISR with sd+0xe8 == 0.  Source guards:
#  1. tx_isp_t40_request_irq sets IRQ_NOAUTOEN before private_request_threaded_irq and clears it after;
#  2. the unconditional disable after the request is gone (it would leave depth 2);
#  3. isp_irq_handle skips a subdev without mapped registers on the core and the walker path.
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [driver/t40]" >&2; exit 2; }
fail=0
n=check_t40_irq_reload_1800
body() { awk -v s="$1" '$0 == s {p=1} p {print} p && /^}/ {exit}' "$f"; }
rq=$(body 'int32_t tx_isp_request_irq(uintptr_t pdev_addr, uintptr_t irq_base)')
[ -n "$rq" ] || { echo "$n: tx_isp_request_irq not found"; exit 1; }
a=$(printf '%s\n' "$rq" | grep -n 'irq_set_status_flags(irq, IRQ_NOAUTOEN);' | head -1 | cut -d: -f1)
b=$(printf '%s\n' "$rq" | grep -n 'private_request_threaded_irq(irq,' | head -1 | cut -d: -f1)
c=$(printf '%s\n' "$rq" | grep -n 'irq_clear_status_flags(irq, IRQ_NOAUTOEN);' | head -1 | cut -d: -f1)
if [ -z "$a" ] || [ -z "$b" ] || [ -z "$c" ] || [ "$a" -ge "$b" ] || [ "$b" -ge "$c" ]; then
	echo "$n: tx_isp_request_irq must request the line with IRQ_NOAUTOEN set (set < request < clear)"; fail=1
fi
if printf '%s\n' "$rq" | grep -B1 'private_disable_irq((unsigned int)irq);' | grep -q -v 'if (line_busy)\|private_disable_irq'; then
	echo "$n: the disable after the request must only run on an already live shared line"; fail=1
fi
ih=$(body 'int32_t isp_irq_handle(int32_t irq, void *dev_id)')
[ "$(printf '%s\n' "$ih" | grep -c 't40_irq_sd_mapped(')" -ge 2 ] || {
	echo "$n: isp_irq_handle must check t40_irq_sd_mapped on the core and the walker path"; fail=1; }
grep -q 'return \*(uint32_t \*)(sd + REGTRACE_TX_ISP_MODULE_BASE_OFFSET) != 0;' "$f" || {
	echo "$n: t40_irq_sd_mapped must test the subdev register base"; fail=1; }
[ $fail = 0 ] && echo "$n: ok"
exit $fail
