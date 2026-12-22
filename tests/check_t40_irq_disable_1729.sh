#!/bin/sh
# check_t40_irq_disable_1729.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1729, beyond vendor)
# The irq-table disable callback (+44) runs under the slot spinlock with irqs off (tx_vic_disable_irq,
# regtrace_core_irq_oem_disable; vendor tx-isp-t40.ko 0x2c90 / 0x79cb0 -> cb 0xd820 -> 0x3a0 disable_irq).
# disable_irq sleeps in synchronize_irq while the threaded handler runs: scheduling while atomic, preempt_count
# -1, rt_mutex WARN in the next sensor i2c write (Eufy T40 stream off).  Checks:
# 1. the registered callback is tx_isp_disable_irq_nosync and it calls disable_irq_nosync, never disable_irq;
# 2. both lock holders call tx_isp_irq_slot_sync() after private_spin_unlock_irqrestore;
# 3. both regtrace stream-off paths turn the core IRQ off after the sensor + VIC stream off (vendor order).
# --mutate: each check must also fail on a one-line mutation of the source.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }

body() { # $1 file, $2 function header line (exact): prints the function body
	awk -v h="$2" '$0 == h {p=1} p {print} p && /^}/ {exit}' "$1"
}
# $1 text, $2 first pattern, $3 later pattern: ok if a line matching $3 follows the first $2 line
after() {
	echo "$1" | awk -v a="$2" -v b="$3" 'index($0, a) && !s {s=1; next} s && index($0, b) {ok=1} END {exit !ok}'
}

run() {
	src=$1; bad=0
	grep -q '^    \*(uintptr_t \*)(base + REGTRACE_IRQ_DISABLE_OFF) = (uintptr_t)tx_isp_disable_irq_nosync;' "$src" ||
		{ echo "check_t40_irq_disable_1729: disable callback is not tx_isp_disable_irq_nosync"; bad=1; }
	cb=$(body "$src" 'static int32_t tx_isp_disable_irq_nosync(uintptr_t dev, uint32_t irq_index)')
	echo "$cb" | grep -q '^    disable_irq_nosync(irq);' && ! echo "$cb" | grep -q 'disable_irq(\|private_disable_irq' ||
		{ echo "check_t40_irq_disable_1729: callback does not use disable_irq_nosync only"; bad=1; }
	sy=$(body "$src" 'static void tx_isp_irq_slot_sync(uintptr_t dev, uint32_t irq_index)')
	echo "$sy" | grep -q '^        synchronize_irq(irq);' ||
		{ echo "check_t40_irq_disable_1729: tx_isp_irq_slot_sync does not synchronize_irq"; bad=1; }
	vd=$(body "$src" 'void *tx_vic_disable_irq(int32_t irq_index)')
	after "$vd" 'private_spin_unlock_irqrestore(' 'tx_isp_irq_slot_sync(irq_table' &&
		echo "$vd" | grep -q '^        synced = 0;' ||
		{ echo "check_t40_irq_disable_1729: tx_vic_disable_irq does not sync after the unlock"; bad=1; }
	od=$(body "$src" 'static int regtrace_core_irq_oem_disable(uintptr_t core_sd,')
	after "$od" 'private_spin_unlock_irqrestore(' 'tx_isp_irq_slot_sync(irq_base, irq_index);' ||
		{ echo "check_t40_irq_disable_1729: core OEM disable does not sync after the unlock"; bad=1; }
	se=$(body "$src" 'static void regtrace_t40_pipe_session_end(void)')
	# the session end must have exactly one core IRQ off, after the VIC/sensor stream off
	echo "$se" | awk '/regtrace_core_irq_stream\(channel, 0\);/ {if (!v) bad=1; n++} /regtrace_framechan_call_vic_stream\(channel, 0\);/ {v=1} END {exit bad || n != 1}' ||
		{ echo "check_t40_irq_disable_1729: session end core IRQ off is not after sensor/VIC"; bad=1; }
	es=$(body "$src" 'static int regtrace_core_event_stream(void *pad_arg, int enable)')
	echo "$es" | awk '/regtrace_t40_pipe_park_ref\(channel\);/ {o=1} o && /regtrace_core_irq_stream\(channel, 0\);/ {if (!v) bad=1; n++} o && /regtrace_framechan_call_vic_stream\(channel, 0\);/ {v=1} END {exit bad || n != 1}' ||
		{ echo "check_t40_irq_disable_1729: stream off turns the core IRQ off before sensor/VIC"; bad=1; }
	return $bad
}

run "$f" || exit 1
echo "check_t40_irq_disable_1729: ok (nosync disable callback, sync after unlock in VIC + core disable, core IRQ off after sensor/VIC in both stream-off paths)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
n=0
for m in 's/= (uintptr_t)tx_isp_disable_irq_nosync;/= (uintptr_t)tx_isp_disable_irq;/' \
	 's/^    disable_irq_nosync(irq);/    disable_irq(irq);/' \
	 's/^        synchronize_irq(irq);/        (void)irq;/' \
	 's/^        tx_isp_irq_slot_sync(irq_table, (uint32_t)irq_index);/        (void)irq_table;/' \
	 's/^        synced = 0;/        synced = 1;/' \
	 's/^        tx_isp_irq_slot_sync(irq_base, irq_index);/        (void)irq_base;/' \
	 '/^        regtrace_fr_mark(0xeaU, (uint32_t)vinum);/a\        regtrace_core_irq_stream(channel, 0);' \
	 '/^        regtrace_t40_pipe_park_ref(channel);/a\        regtrace_core_irq_stream(channel, 0);' \
	 '/regtrace_core_irq_stream(channel, 0);   \/\* #1729/d'; do
	n=$((n + 1))
	sed "$m" "$f" > "$tmp/m.c"
	cmp -s "$f" "$tmp/m.c" && { echo "check_t40_irq_disable_1729: mutation $n did not apply"; exit 1; }
	run "$tmp/m.c" >/dev/null && { echo "check_t40_irq_disable_1729: mutation $n not detected"; exit 1; }
done
echo "check_t40_irq_disable_1729: $n mutations detected"
