#!/bin/sh
# check_t40_core_isr_2121.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2121, #2464)
# The T40 core ISR on the host with a done FIFO that never reports empty: the status work and the 3A handlers of the
# acknowledged interrupt still run (stock tx-isp-t40.ko 0x7b32c always calls ispcore_irqstatus_func and the handlers),
# and the hard interrupt leaves after a few reads.  The old driver returned at once, after 20000 rounds.
# #2464: several finished frames behind one status bit are all delivered, once and in order, on every output.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; V=$d/tx_isp_t40_recovered.c
[ -f "$V" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
run() { # source
	{
		grep '^static uint32_t regtrace_isr_spin_budget = ' "$1"
		awk '/^struct t40_isr_chan \{$/ {p = 1} p {print} /^int64_t ispcore_interrupt_service_routine\(uintptr_t a0\)$/ {q = 1} q && /^}/ {exit}' "$1" |
			sed 's/((int32_t (\*)(uint32_t))(uintptr_t)(uint32_t)irq_func_cb\[slot\])(0)/T40_HOST_CALL(slot)/'
	} > "$T/isr.inc"
	grep -q 'T40_HOST_CALL' "$T/isr.inc" || { echo "ISR not found"; return 3; }
	${HOSTCC:-cc} -O1 -w -fno-strict-aliasing -I"$T" -I"$h" -o "$T/host" "$h/t40_core_isr_2121_host.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	timeout 20 "$T/host"
}
run "$V" || { echo "check_t40_core_isr_2121: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "check_t40_core_isr_2121: ok"; exit 0; }
k=0
while IFS= read -r m; do
	sed "$m" "$V" > "$T/m.c"
	cmp -s "$V" "$T/m.c" && { echo "mutation does not apply: $m"; exit 1; }
	run "$T/m.c" > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed by a case: $m"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'EOF'
s/^    sources = status0 | status1 | err | wake;/    sources = status0 | status1 | err;/
s/^    return sources ? spin : IRQ_NONE;/    return spin;/
s/^        t40_isr_output0_done(a0, tbl, 0, &y, &uv, &spin);/        if (t40_isr_output0_done(a0, tbl, 0, \&y, \&uv, \&spin) == T40_ISR_LEG_BAIL) return 1;/
s/^        leg = t40_isr_output0_done(a0, tbl, 1, &y, &uv, &spin);/&  if (leg == T40_ISR_LEG_BAIL) return 1;/
s/^static uint32_t regtrace_isr_spin_budget = 8;/static uint32_t regtrace_isr_spin_budget = 20000;/
s/^static uint32_t regtrace_isr_spin_budget = 8;/static uint32_t regtrace_isr_spin_budget = 4;/
s/^            head->pending--;        \/\* the frame is dropped.*//
/^            if (head->users >= 2)$/,/^                ent->pending--;$/d
s/^        spin = 0;$//
s/^#define T40_MSCA_DONE_MAX   8U/#define T40_MSCA_DONE_MAX   1U/
s/^#define T40_MSCA_DONE_MAX   8U/#define T40_MSCA_DONE_MAX   4U/
s/^#define T40_MSCA_DONE_MAX   8U/#define T40_MSCA_DONE_MAX   200U/
s/0x1617c + (group << 12) + channel \* 0x100;/0x1617c + channel * 0x100;/
s/0x1617c + (group << 12) + channel \* 0x100;/0x1617c + (group << 12);/
s/T40_MSCA_DONE_MAX && !(readl(state) & 1)/T40_MSCA_DONE_MAX \&\& (!n || !(readl(state) \& 1))/
s/t40_msca_done_merged\[channel\] += n - 1;/t40_msca_done_merged[channel] += n;/
s/^        if (n++)$/        if (++n)/
s/^            t40_isr_drain(a0, 0, 1, 0, &y, &uv);/            Tzn_Msca_addr_fifo_read(0, 1, (uintptr_t)\&y, (uintptr_t)\&uv); regtrace_core_isr_frame_done(0, 0, 1, y, uv, NULL);/
s/^        regtrace_core_isr_frame_done(src->pad, group, channel, \*y, \*uv, &desc);     \/\* OEM 0x7c1c4.*/        if (readl(win + ready) \& 1) &/
EOF
echo "check_t40_core_isr_2121: $k/$k mutations killed"
