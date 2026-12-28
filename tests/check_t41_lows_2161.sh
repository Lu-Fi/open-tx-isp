#!/bin/sh
# check_t41_lows_2161.sh [--mutate]   (openimp #2161)
# T41 tuning lows.  Host run of the driver's own functions: TOP bypass word against a day/night interrupt in the middle
# of SetModuleControl, stock order of the MDNS / LCE steps, module ratios with a refused strength, AF part of
# SetStatisConfig.  Source guard: BLC / GIB either-or, statistics lock, error paths.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; I=$H/../driver/include
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
body() { awk -v h="$2" '!p&&index($0,h)&&/^[a-z]/&&!/;$/{p=1} p{print} p&&/^}/{exit}' "$1"; }
flat() { body "$1" "$2" | tr -d '\n\t'; }
no() { echo "check_t41_lows_2161: $1"; return 1; }

run() { # dir with the driver sources
	r=$1/tx_isp_t41_recovered.c
	{
		cat <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#define __user
#define BIT(n) (1U << (n))
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define DEFINE_SPINLOCK(n) int n
#define DEFINE_MUTEX(n) int n
#define spin_lock_irqsave(l, f) ((f) = 0, (*(l))++, held++)
#define spin_unlock_irqrestore(l, f) ((void)(f), (*(l))--, held--)
#define mutex_lock(l) ((*(l))++)
#define mutex_unlock(l) ((*(l))--)
#define t41_note(...) ((void)0)
#define smp_wmb() ((void)0)
#define cmpxchg(p, o, n) (*(p) == (o) ? (*(p) = (n), (o)) : *(p))
#define private_copy_from_user(d, s, n) (memcpy(d, s, n), 0)
#define private_copy_to_user(d, s, n) (memcpy(d, s, n), 0)
#define t41_kernel_data_ptr(p) ((p) != NULL)
#include "tx_isp/tx_isp_top.h"
#include "tx_isp/tx_isp_tuning_abi.h"
#include "tx_isp_t41_modctl.h"
#include "tx_isp_t41_af.h"
static int held, step, s_start, s_lce, s_top, s_trig, irq_after_plan, unlocked;
static uint32_t top_reg;
static unsigned char top_bypass_global[8] __attribute__((aligned(4))), day[64], night[64];
static uint32_t tparamsP_storage[2], tparams_day, tparams_night, t41_dn_top_last;
static int t41_dn_top = 1;
static struct { uint32_t paddr; } t41_mdns_buf_info[1] = { { 1 } };
static int t41_mdns_info_checked(int c) { return 1; }
static int t41_dfg_ready(void) { return dfg_on; }
C
	} | sed 's/^static int held,/static int dfg_on, held,/' > "$T/h.c"
	cat >> "$T/h.c" <<'C'
static int system_reg_write(uint32_t r, uint32_t v)
{
	if (r == 0x40) { top_reg = v; s_top = ++step; if (!held) unlocked++; }
	return 0;
}
static int tisp_mdns_start(uint32_t c) { s_start = ++step; return 0; }
static int tisp_mdns_reg_trig(uint32_t c) { s_trig = ++step; return 0; }
static int tisp_lce_top_change_state(uint32_t c) { s_lce = ++step; return 0; }
C
	sed -n '/^static uint32_t t41_modctl_mask, t41_modctl_value;/p;/^static DEFINE_SPINLOCK(t41_top_lock);/p' "$r" >> "$T/h.c"
	body "$r" ' t41_top_rmw(' >> "$T/h.c"
	body "$r" ' t41_top_restore_bypass(' >> "$T/h.c"
	body "$r" ' t41_dn_apply_top(' >> "$T/h.c"
	cat >> "$T/h.c" <<'C'
/* the ISP interrupt applies a day/night switch right after the plan was made */
static int plan_irq(unsigned o, unsigned k, const unsigned char *c, unsigned m, unsigned v, unsigned *t, unsigned *nm, unsigned *nv)
{
	int ret = t41_modctl_plan(o, k, c, m, v, t, nm, nv);
	if (irq_after_plan) t41_dn_apply_top(1);
	return ret;
}
#define t41_modctl_plan plan_irq
static DEFINE_MUTEX(t41_modctl_lock);
C
	body "$r" ' t41_tuning_module_control(' >> "$T/h.c"
	cat >> "$T/h.c" <<'C'
static uint32_t tisp_tattr, t41_ratio_sinter, t41_ratio_pending;
static int t41_safe_ae_controller = 1, f_drc, f_dpc, f_dfg, f_mdns, n_drc, n_dpc, n_dfg, n_mdns;
static int t41_drc_ratio_ready(void) { return 1; }
static int t41_dpc_ratio_ready(void) { return 1; }
static int t41_drc_ratio_apply(unsigned r) { n_drc++; return f_drc; }
static int t41_dpc_ratio_apply(unsigned r) { n_dpc++; return f_dpc; }
static int t41_dfg_ratio_apply(void) { n_dfg++; return f_dfg; }
static int tisp_s_mdns_ratio(uint32_t c) { n_mdns++; return f_mdns; }
static int t41_sdns_info_checked(int c) { return 1; }
static int t41_module_ratio_apply(uint32_t c, unsigned p) { return 0; }
C
	body "$r" ' t41_ratio_undo(' >> "$T/h.c"
	body "$r" ' t41_tuning_module_ratio(' >> "$T/h.c"
	cat >> "$T/h.c" <<'C'
static int bad;
#define CK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad++; } } while (0)
static unsigned tattr_w[256], req_w[32], out_w[32];
static uint8_t params[T41_AF_PARAM_BYTES] __attribute__((aligned(4))), ws[T41_AF_WS_BYTES] __attribute__((aligned(4)));
static struct tx_isp_tuning_t41_ratio_unit un[5];
static int ratio_set(int *f)
{
	int i, r;
	memset(tattr_w, 0, sizeof(tattr_w)); tisp_tattr = (uint32_t)(uintptr_t)tattr_w;
	for (i = 0; i < 5; i++) { ((u8 *)tattr_w)[188 + i * 8] = 128; un[i].en = 1; un[i].ratio = 60 + i; }
	n_drc = n_dpc = n_dfg = n_mdns = 0; t41_ratio_pending = 0;
	if (f) *f = -EINVAL;
	tx_isp_tuning_t41_module_ratio_pack((u8 *)req_w, TX_ISP_TUNING_T41_MODULE_RATIO_BYTES, un, 5);
	r = t41_tuning_module_ratio(0, 0, (uintptr_t)req_w);
	if (f) *f = 0;
	return r;
}
static unsigned rget(int i) { return tattr_w[(184 + i * 8) / 4] ? ((u8 *)tattr_w)[188 + i * 8] : 999; }
int main(void)
{
	uint32_t *top = (uint32_t *)(void *)top_bypass_global, key, i, regs[T41_AF_MAX_REGS][2];
	uint8_t req[28], attr[24] = { 0 };
	int *f[4] = { &f_drc, &f_dpc, &f_dfg, &f_mdns };
	int unit[4] = { TX_ISP_TUNING_T41_RATIO_DRC, TX_ISP_TUNING_T41_RATIO_DPC, TX_ISP_TUNING_T41_RATIO_DEFOG, TX_ISP_TUNING_T41_RATIO_TEMPER };
	unsigned n;

	dfg_on = 1;
	/* module control: MDNS + ADR on, night switch (bit 16) between plan and write */
	night[4 + 16] = 1; day[4 + 13] = night[4 + 13] = 1; day[4 + 7] = night[4 + 7] = 1;
	tparams_day = (uint32_t)(uintptr_t)day; tparams_night = (uint32_t)(uintptr_t)night; tparamsP_storage[0] = tparams_day;
	*top = 0xfc000000U | BIT(13) | BIT(7); key = 0; irq_after_plan = 1;
	CK(t41_tuning_module_control(0, 0, (uintptr_t)&key) == 0);
	CK(*top == (0xfc000000U | BIT(16)) && top_reg == *top);		/* both changes are in */
	irq_after_plan = 0; step = s_start = s_lce = s_top = s_trig = 0;
	key = BIT(16) | BIT(13) | BIT(7);
	CK(t41_tuning_module_control(0, 0, (uintptr_t)&key) == 0 && *top == (0xfc000000U | key));
	CK(s_start && s_lce && s_start < s_top && s_lce < s_top && s_trig > s_top);	/* stock 0x6c20c */
	step = s_start = s_lce = s_trig = 0; key |= BIT(4);
	CK(t41_tuning_module_control(0, 0, (uintptr_t)&key) == 0 && !s_start && !s_lce && !s_trig);
	CK(t41_top_restore_bypass(BIT(4)) == 0 && (*top & BIT(4)) && top_reg == *top);	/* the override outlives a restore */
	CK(!unlocked && !held);
	/* ratios: one module refuses, its entry goes back, the others are served, the retry runs */
	CK(ratio_set(NULL) == 0 && n_drc == 1 && n_dpc == 1 && n_dfg == 1 && n_mdns == 1);
	for (n = 0; n < 5; n++) CK(rget(n) == 60 + n);
	for (i = 0; i < 4; i++) {
		CK(ratio_set(f[i]) == -EINVAL && n_drc == 1 && n_dpc == 1 && n_dfg == 1 && n_mdns == 1);
		for (n = 0; n < 5; n++) CK(rget(n) == (n == (unsigned)unit[i] ? 999 : 60 + n));
		CK(t41_ratio_pending == BIT(TX_ISP_TUNING_T41_RATIO_SINTER));
		n_drc = n_dpc = n_dfg = n_mdns = 0;
		CK(t41_tuning_module_ratio(0, 0, (uintptr_t)req_w) == 0 && n_drc + n_dpc + n_dfg + n_mdns == 1 && rget(unit[i]) == 60 + (unsigned)unit[i]);
	}
	/* AF attribute: stock 0x6dd50 / 0x2e7a8 field map */
	for (i = 0; i < 28; i++) req[i] = 0x30 + i;
	memset(req, 0, 14); req[0] = 1; req[4] = 20; req[8] = 6; req[12] = 15; req[13] = 14;
	ws[T41_AF_WS_HW_DONE] = 1;
	CK(t41_af_attr_set(params, ws, attr, req, 1920, 1080) == 0);
	CK(attr[8] == 1 && attr[9] == 0x40 && !memcmp(attr + 10, req + 18, 8) && !memcmp(attr + 22, req + 26, 2));
	CK(attr[18] == 20 && attr[19] == 6 && attr[20] == 15 && attr[21] == 14);
	CK(!memcmp(params + 0x1d8, req + 18, 4) && params[0x202] == req[22] && !memcmp(params + 0x1d4, req + 24, 4));
	CK(params[0x50] == 20 && params[0x4c] == 6 && params[0x52] == 15 && params[0x4e] == 14 && !ws[T41_AF_WS_HW_DONE]);
	n = t41_af_hw_param(params, ws, 1920, 1080, regs);
	CK(n == T41_AF_MAX_REGS && regs[0][0] == 0x1a004 && regs[0][1] == ((15U << 28) | (20 << 16) | 6 | (14 << 12)));
	CK(t41_af_attr_set(params, ws, attr, req, 1920, 1080) == 0 && ws[T41_AF_WS_HW_DONE] == 1);
	memcpy(ws + 64, params, 756); req[13] = 0; req[18] = 9;
	CK(t41_af_attr_set(params, ws, attr, req, 1920, 1080) == -1 && !memcmp(ws + 64, params, 756) && attr[21] == 14);
	req[13] = 14; req[5] = 1;
	CK(t41_af_attr_set(params, ws, attr, req, 1920, 1080) == -1 && !memcmp(ws + 64, params, 756));
	return bad ? 1 : 0;
}
C
	gcc -w -no-pie -fno-pie -O1 -I"$1" -I"$I" -o "$T/h" "$T/h.c" "$I/../common/tx_isp_tuning_abi.c" 2> "$T/cc" || { head -3 "$T/cc"; no "host test does not build"; return 1; }
	timeout 20 "$T/h" || { no "host test failed"; return 1; }
}
src() {
	r=$1/tx_isp_t41_recovered.c
	flat "$r" ' t41_dn_bank_workfn(' | grep -q 'wdr_en == 1)T41_DN_STEP(17, tisp_blc_dn_params_refresh(0));else.*T41_DN_STEP(19, tisp_gib_dn_params_refresh(0, mode));' || { no "day/night: BLC in a WDR mode, else GIB"; return 1; }
	flat "$r" ' tisp_ae_interrupt_hist(' | grep -q 'if (ae_kthread_num == 0) {.*event\[2\] = 1;' || { no "AE event only without the AE thread"; return 1; }
	for x in "$r: t41_ae_stats_to(" "$r: t41_tuning_statis_config(" "$1/tx_isp_t41_ae_c.inc: t41ae_api_long_process("; do
		y=$(flat "${x%%:*}" "${x#*:}")
		echo "$y" | grep -q 'spin_lock_irqsave(&t41_ae_last_lock' || { no "${x#*:}: histogram reply without the lock"; return 1; }
		echo "$y" | grep -q 'local_irq_save' && { no "${x#*:}: interrupts off does not stop the second CPU"; return 1; }
	done
	flat "$r" ' t41_tuning_statis_config(' | grep -q 'if (parts & 4) {.*t41_af_set_attr(req + T41_STATIS_AF);' || { no "AF part not handed to the AF block"; return 1; }
	flat "$r" ' tisp_dmsc_init(' | grep -q 'if (ret) {  *private_vfree(runtime);  *private_kfree(info);  *dmsc_info\[vinum\] = 0;' || { no "dmsc init leaves its state after an error"; return 1; }
	flat "$r" ' tisp_gib_init(' | grep -q 'if (gib_info\[channel\]).*return -EBUSY;.*private_kmalloc' || { no "gib init: second init leaks"; return 1; }
	x=$(awk '/t41_msca_live\[channel\] = cfg;/{p=1} p{print} p&&/curve_bounds =/{exit}' "$r" | tr -d '\n\t')
	echo "$x" | grep -q 'live_valid\[channel\] = false;.*return curve_ret;.*live_valid\[channel\] = true;' || { no "scaler cache valid before the curves are in"; return 1; }
	# every read-modify-write of the TOP word goes through the lock; the WDR switch and the init own it alone
	grep -nE '\*bypass *(\||&)=|top_bypass_global\)\[(0|channel)\] *(\||&)=' "$r" "$1"/*.inc | grep . && { no "TOP bypass word changed without t41_top_lock"; return 1; }
	return 0
}
all() { src "$1" && run "$1"; }
all "$D" || exit 1
if [ $mut = 1 ]; then
	k=0; mkdir "$T/m"
	while IFS='|' read -r file e; do
		rm -rf "$T/m"; mkdir "$T/m"; cp "$D"/*.h "$D"/*.inc "$D"/tx_isp_t41_recovered.c "$T/m/"
		sed -i "$e" "$T/m/$file"; cmp -s "$D/$file" "$T/m/$file" && { no "mutant did not apply: $e"; exit 1; }
		all "$T/m" > /dev/null 2>&1 && { no "mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
tx_isp_t41_recovered.c|s/\*bypass = (\*bypass & ~(old ^ top)) | (top & (old ^ top));/*bypass = top;/
tx_isp_t41_recovered.c|s/^        (void)tisp_mdns_start(0);/        ;/
tx_isp_t41_recovered.c|s/t41_ratio_undo(tuning, last, TX_ISP_TUNING_T41_RATIO_DPC);//
tx_isp_t41_recovered.c|s/t41_ratio_undo(tuning, last, TX_ISP_TUNING_T41_RATIO_TEMPER);//
tx_isp_t41_recovered.c|s/if (ae_kthread_num == 0) {	/if (1) {	/
tx_isp_t41_recovered.c|s/live_valid\[channel\] = false;	/live_valid[channel] = true;	/
tx_isp_t41_recovered.c|s/->wdr_en == 1)/->wdr_en != 1)/
tx_isp_t41_recovered.c|s/    t41_top_rmw(0, BIT(21));/    *bypass |= BIT(21);/
tx_isp_t41_af.h|s/ws\[T41_AF_WS_HW_DONE\] = 0;/;/
tx_isp_t41_af.h|s/attr\[i\] = req\[8 + i\];/attr[i] = req[7 + i];/
tx_isp_t41_af.h|s/wr16(params, grid\[i\], old\[i\]);/wr16(params, grid[i], new[i]);/
tx_isp_t41_ae_c.inc|s/spin_lock_irqsave(&t41_ae_last_lock, flags)/local_irq_save(flags)/
M
	echo "check_t41_lows_2161: $k/12 mutants killed"
fi
echo "check_t41_lows_2161: ok"
