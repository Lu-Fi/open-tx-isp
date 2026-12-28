#!/bin/sh
# check_t40_msca_quiesce_2576.sh [--mutate]   (openimp #2576)
# T40: a scaler output is switched off and its last frame awaited before the sensor stops and the address FIFO is cleared,
# it is not switched on without an address, and no address outside rmem reaches the FIFO.  Extracts the driver functions
# into t40_msca_quiesce_2576_host.c (MSCA model) and checks the call sites.  --mutate: every mutant must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c; N=check_t40_msca_quiesce_2576
[ -r "$f" ] || { echo "$N: $f not readable"; exit 1; }
t=$(mktemp -d) || exit 1; trap 'rm -rf "$t"' EXIT
fn() { awk -v h="$2" 'index($0,h)==1 && !/;$/{p=1} p{print} p&&/^}/{exit}' "$1"; }
run() { # source: 0 = passes
	{
		grep -E '^static (uint32_t|unsigned int) t40_msca_(rmem_base|filled|held|frame_starts|quiesce_timeouts)|^#define T40_MSCA_QUIESCE_MS' "$1"
		fn "$1" 'static bool t40_msca_target_ok('
		fn "$1" 'static void t40_msca_address_queued('
		fn "$1" 'static void t40_msca_addresses_dropped('
		fn "$1" 'static void t40_msca_output_quiesce('
		fn "$1" 'static int regtrace_t40_msca_write_work_en('
	} > "$t/fn.inc"
	${CC:-cc} -std=gnu11 -Wall -Wno-unused-parameter -DFN_FILE="\"$t/fn.inc\"" -o "$t/h" "$H/t40_msca_quiesce_2576_host.c" > "$t/cc.log" 2>&1 || { echo "$N: host build failed"; [ -z "$V" ] || head -5 "$t/cc.log"; return 1; }
	timeout 20 "$t/h" > "$t/out" 2>&1 || { sort "$t/out" | uniq -c | head -6; return 1; }
	order "$1" 'static int regtrace_core_event_stream(' 't40_msca_output_quiesce(channel);' 'regtrace_core_first_frame_regs(0);' &&
	order "$1" 'static int regtrace_core_event_clear(' 't40_msca_addresses_dropped((uint32_t)channel);' 'tisp_channel_main_fifo_clear(tisp_id);' &&
	order "$1" 'int64_t ispcore_interrupt_service_routine(' 't40_msca_frame_starts++;' 'writel(status0, win + 0x40024);' &&
	order "$1" 'int64_t Tzn_Msca_addr_fifo_write(' 'if (!t40_msca_target_ok(y_phys, 1) || !t40_msca_target_ok(uv_phys, 1))' 'regtrace_core_write(REGTRACE_T40_MSCA_Y_FIFO_WRITE_REG + bank, y);' &&
	order "$1" 'int64_t Tzn_Msca_addr_fifo_write(' 'regtrace_core_write(REGTRACE_T40_MSCA_UV_FIFO_WRITE_REG + bank, uv);' 't40_msca_address_queued(channel);' &&
	grep -qF 'if (!ret && !t40_msca_target_ok(dma_buffer.y_dma, dma_buffer.layout.sizeimage))' "$1" &&
	grep -qF 'if (regtrace_t40_boot_rmem(&t40_msca_rmem_base, &t40_msca_rmem_size))' "$1"
}
order() { # source, function, first line, second line: both once in the function, in this order
	fn "$1" "$2" | awk -v a="$3" -v b="$4" 'index($0,a)&&!x{x=NR} index($0,b)&&!y{y=NR} END{exit !(x&&y&&x<y)}' || { echo "$N: $2: '$3' is not before '$4'"; return 1; }
}
V=1; run "$f" || exit 1; V=
echo "$N: ok"
[ $mut = 1 ] || exit 0
k=0
while read -r m; do
	sed "$m" "$f" > "$t/m.c"
	! cmp -s "$t/m.c" "$f" || { echo "$N: mutation does not apply: $m"; exit 1; }
	if run "$t/m.c" > /dev/null; then echo "$N: mutation survived: $m"; exit 1; fi
	k=$((k + 1))
done <<'MUT'
s/^        t40_msca_output_quiesce(channel);.*$//
s/^        t40_msca_addresses_dropped((uint32_t)channel);$//
s/^        t40_msca_frame_starts++;.*$/        ;/
s/^		t40_msca_address_queued(channel);$/		;/
s/^    t40_msca_held = hw_value .*$/    t40_msca_held = 0;/
s/^    hw_value &= ~t40_msca_held;$//
s/^    t40_msca_filled &= ~(1U << channel);$//
s/^    t40_msca_held &= ~bit;$//
s/^        regtrace_core_write(REGTRACE_T40_MSCA_WORK_EN_REG, work_en & ~bit);$/        ;/
s/^        from++;$/        ;/
s/^    while ((int32_t)(READ_ONCE(t40_msca_frame_starts) - from) <= 0) {$/    while (0) {/
s/^        if (time_after(jiffies, end)) {$/        if (0) {/
s/^    if (!(work_en & bit))$/    if (0)/
s/^    if (!phys || phys >= REGTRACE_PHYS_DRAM_TOP/    if (phys >= REGTRACE_PHYS_DRAM_TOP/
s/^    phys -= t40_msca_rmem_base;.*$//
s/^    return phys < t40_msca_rmem_size \&\& len/    return len/
s/^    return phys < t40_msca_rmem_size && len <= .*$/    return phys < t40_msca_rmem_size;/
s/^    if (!ret && !t40_msca_target_ok(dma_buffer.*$/    if (0)/
MUT
echo "$N: $k/$k mutations killed"
