#!/bin/sh
# check_t41_isp_restart_2497.sh [--mutate]   (openimp #2497)
# After an input stop (0x200 bit 0, idle bit 0x204) the T41 ISP takes no frame from the next IPC trigger (0x1004 / 0x1000)
# until 0x24 bit 2 was pulsed (device .34: 0 of 2 restarts without, 2 of 2 with the pulse; clearing 0x200 bit 0 or a
# deferred start do not help). Stock pulses it after the same stop in tisp_s_wdr_en (tx-isp-t41.ko 0x6c8c0-0x6c8e4).
# Runs the real stop block and t41_isp_stop_reset on a register model.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
run() {
	{
		cat <<'C'
#include <stdint.h>
#include <stdio.h>
static uint32_t r24 = 0x39, wait_n; static int stopped, idle, reset_ok, t41_isp_stream_started = 1;
static uint32_t system_reg_read(uint32_t r)
{
	if (r == 0x204) { if (stopped && ++wait_n > 3) idle = 1; return idle; }
	return r == 0x24 ? r24 : 0;
}
static int system_reg_write(uint32_t r, uint32_t v)
{
	if (r == 0x200 && (v & 1)) stopped = 1;
	if (r == 0x24) { if (idle && (r24 & 4) && !(v & 4)) reset_ok = 1; r24 = v; }
	return 0;
}
static void isp_interrupts_disable(uintptr_t s, int v) { (void)s; (void)v; }
static void cpu_relax(void) { }
#define printk(...) ((void)0)
#define KERN_WARNING
C
		awk '/^static void t41_isp_stop_reset\(void\)$/{p=1} p{print} p&&/^}/{exit}' "$1"
		echo 'int main(void) { void *sd_arg = 0; int stream_arg[2] = { 0, 0 };'
		awk '/^int ispcore_video_s_stream\(void \*sd_arg, int32_t \*stream_arg\)$/{s=1} s&&/^                unsigned int spins;$/{p=1} p{print} p&&/t41_isp_stream_started = -1;/{exit}' "$1"
		echo 'if (!stopped || !idle || !reset_ok || r24 != 0x39 || t41_isp_stream_started != -1) { printf("FAIL stop leaves an ISP that does not restart: stop %d idle %d reset %d reg24 %#x\n", stopped, idle, reset_ok, r24); return 1; } return 0; }'
	} > "$T/m.c"
	${CC:-cc} -w -o "$T/h" "$T/m.c" 2>"$T/err" || { head -5 "$T/err"; return 1; }
	"$T/h"
}
run "$f" || { echo "check_t41_isp_restart_2497: FAIL"; exit 1; }
echo "check_t41_isp_restart_2497: ok"
[ $mut = 1 ] || exit 0
k=0
while read -r e; do
	sed "$e" "$f" > "$T/mut.c"; cmp -s "$f" "$T/mut.c" && { echo "check_t41_isp_restart_2497: mutant did not apply: $e"; exit 1; }
	run "$T/mut.c" > "$T/out" 2>&1 && { echo "check_t41_isp_restart_2497: mutant survived: $e"; exit 1; }
	grep -q FAIL "$T/out" || { echo "check_t41_isp_restart_2497: mutant broke the build: $e"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'M'
/^                t41_isp_stop_reset();$/d
s/^    system_reg_write(0x24, v | 4);$/    ;/
s/^    system_reg_write(0x24, v & ~4U);$/    ;/
s/^    system_reg_write(0x24, v & ~4U);$/    system_reg_write(0x24, 0);/
s/^                system_reg_write(0x200, system_reg_read(0x200) | 1);$/                t41_isp_stop_reset(); system_reg_write(0x200, 1); if (0)/;/^                t41_isp_stop_reset();$/d
M
echo "check_t41_isp_restart_2497: $k/$k mutants killed"
