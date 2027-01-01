/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 vendor AE (t41_vendor_ae=1): runtime for the mechanically translated
 * H20250310a AE chain in tx_isp_t41_vae_gen.inc.
 *
 * tools/t41_vae/gen.sh (asm2c.py) turns every OEM instruction of tisp_ae_calc_process
 * and its callees into one C statement on 32-bit register variables, so the
 * lifter defect classes (64-bit pairs, lhu/lw, pointer scaling, lost tail
 * calls, unbound args, wrong .bss/.rodata anchors) cannot occur: relocations
 * are resolved by symbol name against the driver's own objects.
 *
 * Every load/store/call goes through a guard: an address outside the kernel
 * map (NULL + offset, unrelocated table entries) is recorded as a fault and
 * skipped instead of oopsing.  Included at the end of tx_isp_t41_recovered.c.
 */
#ifndef TX_ISP_T41_VAE_H
#define TX_ISP_T41_VAE_H

typedef u64 (*vae_fn_t)(u32, u32, u32, u32, u32);

static u32 vae_faults;
static u32 vae_fault_addr, vae_fault_pc;
static u32 vae_calls;
static u32 vae_tisp_ae_hist[2104 / 4];
static u32 vae_ta_custom_en[2];
/* custom AE library (#76): last values tisp_ae_algo_handle applied (event push only on a change), per channel */
static u32 vae_ta_custom_again[2], vae_ta_custom_ev[2], vae_ta_custom_ev_short[2], vae_ta_custom_tgain[2], vae_ta_custom_tgain_short[2];
/* openimp #2708: tisp_init rebuilt the gain blocks, the library's first answer must reach them (Q10 values, never 0) */
static void t41_custom_ae_gates_open(u32 ch)
{
	if (ch > 1)
		return;
	vae_ta_custom_ev[ch] = 0;
	vae_ta_custom_tgain[ch] = 0;
	vae_ta_custom_again[ch] = 0;
	vae_ta_custom_ev_short[ch] = 0;
	vae_ta_custom_tgain_short[ch] = 0;
}
static u32 vae_ae_ceguang[320 / 4];
/* no code takes these locks any more (api_ae_long_process is C with irq-off sections); kept for the test harness and the oracle's data list */
static u32 vae_slock[4] __attribute__((used));
static const char vae_str[] = "t41-vae";

static noinline void vae_fault_note(u32 addr, u32 pc)
{
	if (!vae_faults++) {
		vae_fault_addr = addr;
		vae_fault_pc = (u32)(uintptr_t)__builtin_return_address(0);
	}
	if (vae_faults <= 8)
		printk(KERN_WARNING "t41: vendor AE guard addr=%#x off=%#x from=%pS\n",
		       addr, pc, __builtin_return_address(0));
}

static inline bool vae_ok(u32 a, u32 align)
{
	return a >= 0x80000000U && a < 0xfffff000U && !(a & align);
}

#define VAE_LD(name, type, align) \
static noinline u32 vae_##name(u32 a, u32 pc) \
{ \
	if (unlikely(!vae_ok(a, align))) { vae_fault_note(a, pc); return 0; } \
	return (u32)*(volatile type *)(uintptr_t)a; \
}
VAE_LD(lw, u32, 3)
VAE_LD(lhu, u16, 1)
VAE_LD(lbu, u8, 0)
static inline u32 vae_lh(u32 a, u32 pc) { return (u32)(s32)(s16)vae_lhu(a, pc); }
static inline u32 vae_lb(u32 a, u32 pc) { return (u32)(s32)(signed char)vae_lbu(a, pc); }

#define VAE_ST(name, type, align) \
static noinline void vae_##name(u32 a, u32 v, u32 pc) \
{ \
	if (unlikely(!vae_ok(a, align))) { vae_fault_note(a, pc); return; } \
	*(volatile type *)(uintptr_t)a = (type)v; \
}
VAE_ST(sw, u32, 3)
VAE_ST(sh, u16, 1)
VAE_ST(sb, u8, 0)

/* Accesses to the function's own frame array vframe[] (generated "sp + N"):
 * always a valid, aligned kernel stack address, so no guard (same result as
 * the guarded access, which could never fault there).  Plain (not volatile)
 * since openimp #1480: the compiler keeps the OEM spill slots in registers
 * where it can; vframe escapes to every callee (csp), so stores before a call
 * and loads after it stay. */
#define vf_lw(a)  (*(u32 *)(uintptr_t)(a))
#define vf_lhu(a) ((u32)*(u16 *)(uintptr_t)(a))
#define vf_lbu(a) ((u32)*(u8 *)(uintptr_t)(a))
#define vf_lh(a)  ((u32)(s32)*(s16 *)(uintptr_t)(a))
#define vf_lb(a)  ((u32)(s32)*(signed char *)(uintptr_t)(a))
#define vf_sw(a, v) (*(u32 *)(uintptr_t)(a) = (u32)(v))
#define vf_sh(a, v) (*(u16 *)(uintptr_t)(a) = (u16)(v))
#define vf_sb(a, v) (*(u8 *)(uintptr_t)(a) = (u8)(v))

/* Direct accesses (openimp #1480): the per-frame functions listed in tools/t41_vae/direct_ae.txt /
 * direct_dfg.txt (tools/t41_vae/directpath.py) use one plain load/store like the OEM instruction
 * instead of the noinline guard above (~15 instructions per access, 2.1-3.1x vendor per frame).
 * Those paths only touch the AE/defog state the driver allocated; the guard never fired there on
 * the cameras (its only reports are the divide-by-zero notes of vae_divu).  pc is unused. */
#define vd_lw(a, pc)  (*(u32 *)(uintptr_t)(a))
#define vd_lhu(a, pc) ((u32)*(u16 *)(uintptr_t)(a))
#define vd_lbu(a, pc) ((u32)*(u8 *)(uintptr_t)(a))
#define vd_lh(a, pc)  ((u32)(s32)*(s16 *)(uintptr_t)(a))
#define vd_lb(a, pc)  ((u32)(s32)*(signed char *)(uintptr_t)(a))	/* not s8: a register name in the generated code */
#define vd_sw(a, v, pc) (*(u32 *)(uintptr_t)(a) = (u32)(v))
#define vd_sh(a, v, pc) (*(u16 *)(uintptr_t)(a) = (u16)(v))
#define vd_sb(a, v, pc) (*(u8 *)(uintptr_t)(a) = (u8)(v))

/* hi:lo as one u64 (hi in the upper word); x/0 gives hi=x lo=0 like the XBurst2 divu (openimp #1501) */
static inline u64 vae_divu(u32 x, u32 y, u32 pc)
{
	if (unlikely(!y)) { vae_fault_note(0, pc); return (u64)x << 32; }
	return ((u64)(x % y) << 32) | (x / y);
}
static inline u64 vae_divs(u32 x, u32 y, u32 pc)
{
	s32 a = (s32)x, b = (s32)y;
	if (unlikely(!b || (a == INT_MIN && b == -1))) { vae_fault_note(0, pc); return 0; }
	return ((u64)(u32)(a % b) << 32) | (u32)(a / b);
}

static inline void vae_fn_enter(void) { vae_calls++; }

#ifdef T41_AE_TUNE_DUMP
/* openimp #1259 debug build only (-DT41_AE_TUNE_DUMP): tisp_ae_tune input/output records for the replay oracle
 * tools/ko_emu/oracle_t41_ae_tune.py (format there); ae1259_arm = record count, /proc/ae1259dump = records;
 * one load per boot (the proc entry and the buffer are never freed) */
u64 vae_tisp_ae_tune(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
#define D59_REC 14720U
#define D59_N 24U
static u8 *d59_buf; static u32 d59_n, d59_cnt, d59_trig, d59_ring;
static ssize_t d59_read(struct file *f, char __user *u, size_t n, loff_t *pos)
{
	if (!d59_buf) return 0;
	return simple_read_from_buffer(u, n, pos, d59_buf, D59_REC * 2 * d59_cnt);
}
static const struct file_operations d59_fops = { .owner = THIS_MODULE, .read = d59_read };
static int d59_arm_set(const char *val, const struct kernel_param *kp)
{
	int n = 0;
	if (kstrtoint(val, 0, &n)) return -EINVAL;
	if (!d59_buf) { d59_buf = vzalloc(D59_REC * 2 * D59_N); if (d59_buf) proc_create("ae1259dump", 0400, NULL, &d59_fops); }
	if (!d59_buf) return -ENOMEM;
	d59_n = 0; d59_cnt = 0; d59_trig = 0; d59_ring = 0; barrier();
	d59_n = n > (int)D59_N ? D59_N : (n < 0 ? 0 : n);
	return 0;
}
static int d59_arm_get(char *b, const struct kernel_param *kp) { return sprintf(b, "%u %u %u %u\n", d59_n, d59_cnt, d59_trig, d59_ring); }
static const struct kernel_param_ops d59_ops = { .set = d59_arm_set, .get = d59_arm_get };
module_param_cb(ae1259_arm, &d59_ops, NULL, 0644);
static void d59_blob(u8 **o, u32 a, u32 n) { if (a >= 0x80000000U && a < 0xfffff000U) memcpy(*o, (void *)(uintptr_t)a, n); *o += n; }
static void d59_snap(u32 slot, u32 seq, u32 ph, u32 a0, u32 a1, u32 a2, u32 a3, u32 csp, u64 rv)
{
	u8 *r = d59_buf + (slot * 2 + ph) * D59_REC, *o = r + 64;
	u32 *h = (u32 *)r, *info = (u32 *)(uintptr_t)ae_info[a0 & 1];
	u32 cp = *(u32 *)(void *)(ae_cache + (a0 & 1) * 4);
	h[0] = 0x39353241; h[1] = seq; h[2] = ph; h[3] = a0; h[4] = a1; h[5] = a2; h[6] = a3; h[7] = csp;
	h[8] = (u32)rv; h[9] = (u32)(rv >> 32); memcpy(&h[10], info, 16); h[14] = cp; h[15] = (u32)(uintptr_t)sensor_ctrl_main_storage;
	d59_blob(&o, a2, 8); d59_blob(&o, a3, 8); d59_blob(&o, (u32)(uintptr_t)info, 16); d59_blob(&o, info[0], 2320);
	d59_blob(&o, info[1], 9752); d59_blob(&o, info[2], 452); d59_blob(&o, cp, 1672);
	d59_blob(&o, (u32)(uintptr_t)sensor_ctrl_main_storage, 424);
}
#endif
static inline u64 vae_call(u32 tg, u32 a0, u32 a1, u32 a2, u32 a3, u32 sp, u32 pc)
{
	if (unlikely(tg < 0x80000000U || (tg & 3))) {
		vae_fault_note(tg, pc);
		return 0;
	}
#ifdef T41_AE_TUNE_DUMP
	if (unlikely(tg == (u32)(uintptr_t)vae_tisp_ae_tune && d59_buf && d59_n > 2 && d59_cnt < d59_n)) {
		u32 *info = (u32 *)(uintptr_t)ae_info[a0 & 1];
		u32 slot;
		u64 rv;

		if (!d59_trig && *(u16 *)(uintptr_t)(info[1] + 8566) == 0) { d59_trig = 1; d59_cnt = 2; }
		slot = d59_trig ? d59_cnt : (d59_ring & 1);
		d59_snap(slot, d59_ring, 0, a0, a1, a2, a3, sp, 0);
		rv = ((vae_fn_t)(uintptr_t)tg)(a0, a1, a2, a3, sp);
		d59_snap(slot, d59_ring, 1, a0, a1, a2, a3, sp, rv);
		d59_ring++;
		if (d59_trig) d59_cnt++; else d59_cnt = d59_ring < 2 ? d59_ring : 2;
		return rv;
	}
#endif
	return ((vae_fn_t)(uintptr_t)tg)(a0, a1, a2, a3, sp);
}

/* ---- external leaves the OEM code calls (same ABI) ---- */
static u64 vae_x_memcpy(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (!vae_ok(x0, 0) || !vae_ok(x1, 0) || x2 > 0x10000) { vae_fault_note(x0, 1); return x0; }
	memcpy((void *)(uintptr_t)x0, (const void *)(uintptr_t)x1, x2);
	return x0;
}
static u64 vae_x_memset(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (!vae_ok(x0, 0) || x2 > 0x10000) { vae_fault_note(x0, 2); return x0; }
	memset((void *)(uintptr_t)x0, (int)x1, x2);
	return x0;
}
static u64 vae_x_private_complete(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (vae_ok(x0, 3))
		private_complete((struct completion *)(uintptr_t)x0);
	return 0;
}
/* T41 is single core: the OEM wrappers reduce to irq save/restore. */
static u64 vae_x___private_spin_lock_irqsave(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	unsigned long flags;

	local_irq_save(flags);
	vae_sw(x1, (u32)flags, 3);
	return 0;
}
static u64 vae_x_private_spin_unlock_irqrestore(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	local_irq_restore((unsigned long)x1);
	return 0;
}
/* OEM system_reg_write(reg, value): only the first two words are arguments;
 * the rest is the emulated 5-word VAE call ABI. */
static u64 vae_x_system_reg_write(u32 reg, u32 value, u32 unused0, u32 unused1, u32 caller_sp)
{
	return (u32)system_reg_write(reg, value);
}
/* OEM debug printf, called as isp_printf(level, format, value0, value1):
 * dropped by design (the stub cannot rebuild the OEM varargs frame). */
static u64 vae_x_isp_printf(u32 level, u32 format, u32 value0, u32 value1, u32 caller_sp)
{
	return 0;
}
/* Events the OEM AE pushes (6: EV update for the gain-indexed modules).
 * Their lifted consumers are not trusted yet: dropped unless enabled in
 * t41_vae_events (bit n = event n); the driver's own gain fanout runs
 * instead (t41_vae_calc_process). */
static unsigned int t41_vae_events;
module_param(t41_vae_events, uint, 0644);
MODULE_PARM_DESC(t41_vae_events, "vendor AE: forward OEM AE event ids (bitmask, default 0)");
static u32 vae_events_seen, vae_events_dropped;
static bool t41_dfg_event(u32 ch, u32 id, u32 ev);
static u64 vae_x_tisp_event_push(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	u32 id = vae_lw(x1 + 8, 5);

	if (t41_dfg_event(x0, id, x1))
		return (u32)tisp_event_push(x0, x1);

	/* The WDR fusion and deghost take their exposure from the events 6 and 10, the short frame its black level and
	 * DPC gain from event 8 (openimp #2156; stock 0x1dc14, 0x1dda4, 0x1db44).  8 and 10 go to their stock handlers;
	 * of the event 6 list only the WDR part runs here, t41_vae_colour_ev_update and the TMO worker do the rest. */
	if (id == 8 || id == 10)
		return (u32)tisp_event_push(x0, x1);
	if (id == 6 && x0 < 2 && !(((uint32_t *)(void *)top_bypass_global)[x0] & 8U))
		tisp_wdr_long_ev_update(x0, 0, vae_lw(x1 + 16, 5), vae_lw(x1 + 20, 5));

	vae_events_seen |= id < 32 ? BIT(id) : BIT(31);
	if (id < 32 && (t41_vae_events & BIT(id)))
		return (u32)tisp_event_push(x0, x1);
	vae_events_dropped++;
	return 0;
}
static u64 vae_x___ashldi3(u32 low, u32 high, u32 shift, u32 unused, u32 caller_sp)
{
	return (((u64)high << 32) | low) << (shift & 63);
}
static u64 vae_x___lshrdi3(u32 low, u32 high, u32 shift, u32 unused, u32 caller_sp)
{
	return (((u64)high << 32) | low) >> (shift & 63);
}
static u64 vae_x___ashrdi3(u32 low, u32 high, u32 shift, u32 unused, u32 caller_sp)
{
	return (u64)((s64)(((u64)high << 32) | low) >> (shift & 63));
}
static u64 vae_x___div64_32(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	u64 n;
	u32 rem;

	if (!vae_ok(x0, 3) || !x1) { vae_fault_note(x0, 3); return 0; }
	n = *(u64 *)(uintptr_t)x0;
	rem = do_div(n, x1);
	*(u64 *)(uintptr_t)x0 = n;
	return rem;
}
static u64 vae_x_div64_u64(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	u64 b = ((u64)x3 << 32) | x2;

	if (!b) { vae_fault_note(0, 4); return 0; }
	return div64_u64(((u64)x1 << 32) | x0, b);
}

#include "tx_isp_t41_vae_gen.inc"

/* Sensor control callbacks (sensor_ctrl_main+324..) the OEM AE reaches. */
static void t41_vae_install_sensor_ctrl(void)
{
	unsigned char *s = sensor_ctrl_main_storage;

	*(void **)(s + 332) = vae_sensor_alloc_analog_gain;
	*(void **)(s + 336) = vae_sensor_alloc_analog_gain_short;
	*(void **)(s + 340) = vae_sensor_alloc_digital_gain;
	*(void **)(s + 348) = vae_sensor_alloc_integration_time;
	*(void **)(s + 352) = vae_sensor_alloc_integration_time_short;
	*(void **)(s + 356) = vae_sensor_set_integration_time;
	*(void **)(s + 360) = vae_sensor_set_integration_time_short;
	*(void **)(s + 364) = vae_sensor_start_changes;
	*(void **)(s + 368) = vae_sensor_end_changes;
	*(void **)(s + 372) = vae_sensor_set_analog_gain;
	*(void **)(s + 376) = vae_sensor_set_analog_gain_short;
	*(void **)(s + 380) = vae_sensor_set_digital_gain;
}

/* openimp #1104 ae_speed: word layout, state and parameters in tx_isp_t41_recovered.c (before the first stock
 * parameter, T41 layout); this update runs before every vendor AE pass */

static noinline __attribute__((noclone)) void t41_ae_speed_update(uint32_t channel, unsigned char *bank)
{
	void *const p[TX_ISP_AE_SPEED_N] = { bank + 0x75c, bank + 0x764, bank + 0x760, bank + 0x664, bank + 0x668, NULL };
	const uint8_t sz[TX_ISP_AE_SPEED_N] = { 2, 2, 2, 4, 4, 4 };
	int mode = READ_ONCE(t41_ae_speed_mode);
	uint32_t q = bank[0x6c0] | (bank[0x6c1] << 8);

	/* openimp #1157: set 2 is not wired into the generated T41 law (its boost would also act on the rise step,
	 * #1126): set 2 runs as set 1 here (same step words, bin boost) */
	if (mode == TX_ISP_AE_SPEED_FAST)
		mode = 1;
	if (channel >= ARRAY_SIZE(t41_ae_speed_st) || (mode == 0 && !t41_ae_speed_st[channel].active) || !q || q > 16)
		return;
	tx_isp_ae_speed_apply_mixed(p, sz, q, mode, t41_ae_speed_custom, &t41_ae_speed_st[channel]);
}

static u32 vae_frames;

/*
 * openimp #1178: CCM and BCSH follow the AE EV like stock.  Stock
 * tisp_ae_long_ev_alloc (0x27950, md5 10534b89) stores the realized EV (u64)
 * at AE state +7472 (0x27af8) and pushes it as event 6 (0x27b50); tisp_long_ev_update
 * (0x1dc14) runs, when the EV changed, tisp_ccm_ev_update (0x65de0) unless
 * TOP bypass bit 9 (0x200) and tisp_bcsh_ev_update (0x5def8) unless bit 15
 * (0x8000), both with ev = (u64 >> 10, 0xffffffff when it does not fit).
 * The lifted event consumers are not trusted (t41_vae_events drops event
 * 6), so the two gates run here on the driver's own CCM/BCSH writers:
 *   tisp_ccm_interp_by_ev (0x65834): only when |ev - info+136| >= info+152
 *     (16, tisp_ccm_init); the saturation is re-read from the EV knots;
 *   tisp_bcsh_interp_by_ev (0x5cccc): only when |ev - info+320| > info+324
 *     (16, tisp_bcsh_init); the EV-interpolated BCSH words follow.
 * The CT stays the one of the last CT update (info+144 / info+312).
 */
static u32 vae_ev_last_lo[2], vae_ev_last_hi[2];
static unsigned int t41_vae_colour_ev = 1;
module_param(t41_vae_colour_ev, uint, 0644);
MODULE_PARM_DESC(t41_vae_colour_ev, "vendor AE: CCM/BCSH follow the AE EV like stock (1, openimp #1178; 0 = A/B)");

static void t41_vae_colour_ev_update(u32 channel, const unsigned char *st)
{
	u32 lo = *(const u32 *)(st + 7472), hi = *(const u32 *)(st + 7476);
	u32 ev, bypass, last, diff;
	uint8_t *ci, *bi;

	if (!t41_vae_colour_ev || channel >= 2)
		return;
	if (!(channel == 0 && t41_gate_take(T41_GATE_CEV)) && lo == vae_ev_last_lo[channel] && hi == vae_ev_last_hi[channel])
		return;					/* 0x1dc14: ev_last / hi compare */
	vae_ev_last_lo[channel] = lo;
	vae_ev_last_hi[channel] = hi;
	ev = (hi >> 10) ? 0xffffffffU : (hi << 22 | lo >> 10);	/* 0x65de0..0x65e00 */
	bypass = ((uint32_t *)(void *)top_bypass_global)[channel];
	ci = (uint8_t *)(uintptr_t)ccm_info;
	if (!(bypass & 0x200U) && channel == 0 && t41_kernel_data_ptr(ci)) {
		last = *(uint32_t *)(void *)(ci + 136);
		diff = last > ev ? last - ev : ev - last;
		if (diff >= *(uint32_t *)(void *)(ci + 152))
			t41_ccm_update(*(uint32_t *)(void *)(ci + 144), ev, 0);
	}
	bi = (uint8_t *)(uintptr_t)bcsh_info;
	if (!(bypass & 0x8000U) && channel == 0 && t41_kernel_data_ptr(bi)) {
		last = *(uint32_t *)(void *)(bi + 320);
		diff = ev >= last ? ev - last : last - ev;
		if (diff > *(uint32_t *)(void *)(bi + 324))
			t41_bcsh_update(*(uint32_t *)(void *)(bi + 312), ev, 0);
	}
	if (t41_ae_diag >= 2)
		printk(KERN_WARNING "t41: vendor AE ev=%u ccm ev/sat=%u/%u bcsh ev=%u\n", ev,
		       ci ? *(uint32_t *)(void *)(ci + 136) : 0, ci ? *(uint32_t *)(void *)(ci + 140) : 0,
		       bi ? *(uint32_t *)(void *)(bi + 320) : 0);
}

int32_t t41_vae_calc_process(uint32_t channel)
{
	u32 argarea[8] __aligned(8) = { 0 };
	u32 *info, faults0;
	unsigned char *cache;
	u64 ret;

	if (channel >= ARRAY_SIZE(ae_info))
		return -EINVAL;
	info = (u32 *)(uintptr_t)ae_info[channel];
	if (!t41_kernel_data_ptr(info) || !t41_kernel_data_ptr((void *)(uintptr_t)info[0]) ||
	    !t41_kernel_data_ptr((void *)(uintptr_t)info[1]))
		return -ENODEV;
	if (!*(u32 *)(void *)(ae_cache + channel * 4))
		*(u32 *)(void *)(ae_cache + channel * 4) =
			(u32)(uintptr_t)(ae_cache_init + channel * 0x688);
	cache = (unsigned char *)(uintptr_t)*(u32 *)(void *)(ae_cache + channel * 4);
	if (*(void **)(sensor_ctrl_main_storage + 356) != vae_sensor_set_integration_time)
		t41_vae_install_sensor_ctrl();
	if (channel == 0)
		t41_vae_antiflick_poll(info, cache);	/* openimp #1259 */
	if (channel == 0)
		t41_vae_dn_poll(cache);			/* openimp #1364 */
	if (channel == 0 && READ_ONCE(t41_ratio_pending))
		t41_module_ratio_apply(0, xchg(&t41_ratio_pending, 0));
	/* zone bank copy in process context (OEM: hist/static IRQ pair) */
	tisp_ae_interrupt_static(channel);
	/* ROI-window ("ai") statistics, the face AE's luma source: OEM
	 * tisp_ae_ai_interrupt_static (ISP IRQ 61) copies 0x19060..0x19074 to
	 * AE state +7448..+7468, which tisp_ae_weight_mean divides by the ROI
	 * area.  The open dispatcher skips IRQ 61 and its recovered body is a
	 * guarded no-op (wrong table anchor), so these stayed 0: face AE metered
	 * luma 0 (division guards in fix_point_div_32, no face effect).  Read
	 * them here per frame in process context instead (issue 90). */
	if (channel == 0 && t41_ae_roi_stats > 0) {
		unsigned char *st = (unsigned char *)(uintptr_t)info[1];
		unsigned int i;

		for (i = 0; i < 6; ++i)
			*(u32 *)(void *)(st + 7448 + 4 * i) =
				system_reg_read(0x19060 + 4 * i);
	}
	{
		/* EV fixed-point precision of the calibration (AE params +0x6c0):
		 * the tone consumers need it to strip the shift again. */
		const unsigned char *ap = (const unsigned char *)(uintptr_t)info[0];
		unsigned int shift = ap[0x6c0] | (ap[0x6c1] << 8);

		if (shift && shift <= 16)
			WRITE_ONCE(t41_ae_ev_shift, shift);
	}
	t41_ae_speed_update(channel, (unsigned char *)(uintptr_t)info[0]);	/* openimp #1104, default off */
	faults0 = vae_faults;
	ret = vae_tisp_ae_calc_process(channel, 0, 0, 0, (u32)(uintptr_t)argarea);
	vae_frames++;
	if (channel < ARRAY_SIZE(t41_vae_hist_frames))
		WRITE_ONCE(t41_vae_hist_frames[channel], t41_vae_hist_frames[channel] + 1);
	{
		/* realized total gain (again * dgain, Q10 linear) -> log2 Q16,
		 * with the OEM's own tisp_log2_fixed_to_fixed */
		/* a custom AE library (#76) bypasses the EV allocation that refreshes ae_cache +576..: its answer is the
		 * realized exposure, tisp_ae_algo_handle keeps it in the AE state +8608.. (stock api_ae_get_exprinfo_attr reads it there) */
		const unsigned char *rz = vae_ta_custom_en[channel] ? (const unsigned char *)(uintptr_t)info[1] + 8608 : cache + 576;
		u32 it = *(u32 *)(rz + 0), ag = *(u32 *)(rz + 4);
		u32 dg = *(u32 *)(rz + 12), gain_q16;
		u64 total = (u64)ag * (dg ? dg : 1024) >> 10;

		if (total > 0x3ffffff)
			total = 0x3ffffff;
		gain_q16 = (u32)vae_tisp_log2_fixed_to_fixed((u32)total << 6, 16, 16, 0,
							(u32)(uintptr_t)argarea);
		/* proc/IMP getters report the safe AE state: mirror the
		 * realized vendor exposure there */
		t41_safe_ae[channel].integration = it;
		t41_safe_ae[channel].again = ag;
		WRITE_ONCE(t41_safe_ae[channel].sensor_dgain, *(u32 *)(rz + 8));	/* openimp #2152 */
		WRITE_ONCE(t41_safe_ae[channel].isp_dgain, dg);
		/* the limits follow a frame rate change (openimp #2150): Get and isp-m0 showed those of the stream start */
		t41_safe_ae[channel].min_integration = *(u32 *)(cache + 0x260);
		t41_safe_ae[channel].max_integration = *(u32 *)(cache + 0x270);
		t41_safe_ae[channel].frames++;
		t41_safe_ae[channel].last_mean_q8 = *(u32 *)(cache + 1520) << 8;
		t41_safe_ae_sensor[channel].log2_q16 = gain_q16;
		t41_safe_ae_integration = it;
		t41_safe_ae_gain_q16 = gain_q16;
		t41_tmo_exposure(it, gain_q16);
		if ((t41_safe_gain_fanout_mask & 0x3fU) &&
		    gain_q16 != t41_safe_gain_last_q16)
			t41_apply_safe_gain_fanout(channel, gain_q16,
						   t41_safe_gain_fanout_mask & 0x3fU);
	}
	if (!vae_ta_custom_en[channel])
		t41_vae_colour_ev_update(channel, (const unsigned char *)(uintptr_t)info[1]);
	if (vae_frames <= 30 || (t41_ae_diag == 1 && !(vae_frames % 25)) || t41_ae_diag >= 2 ||
	    (vae_faults != faults0 && vae_faults <= 8))
		printk(KERN_WARNING
		       "t41: vendor AE f=%u ret=%d it=%u ag=%u dg=%u ev=%u mean=%u g16=%u faults=%u ev-ids=%#x\n",
		       vae_frames, (int)ret, *(u32 *)(cache + 576), *(u32 *)(cache + 580),
		       *(u32 *)(cache + 588), *(u32 *)(cache + 1524),
		       *(u32 *)(cache + 1520), t41_safe_ae_gain_q16, vae_faults,
		       vae_events_seen);
	return (int32_t)ret;
}

/*
 * Custom AE algorithm library (IMP_ISP_SetAeAlgoFunc, #76).
 *
 * Stock tx_isp_unlocked_ioctl (T41 1.2.5 / 1.2.6 tx-isp-t41.ko, reference: the same module with symbols): libimp registers the user callbacks
 * in IMP_ISP_EnableSensor and runs one worker thread that loops
 *   0xc004541b  get handle   tx_isp_get_ae_algo_handle: wait for ae_algo_comp, fill the info block (statistics + exposure), copy 2002 bytes out
 *   0xc004541c  set handle   tisp_ae_algo_handle(channel, answer): the library's exposure goes to the sensor through sensor_ctrl_main
 * and registers / unregisters with
 *   0xc004541d  open         tx_isp_set_ae_algo_open: tisp_ae_algo_init(channel, 1, init attribute), allocate the info block, init ae_algo_comp
 *   0xc004541e  close        tisp_ae_algo_deinit + tisp_ae_algo_init(channel, 0, 0) + kfree(info block)
 * The stock module has ONE channel (one 16 byte completion, one info pointer); the second-sensor ioctl 0xc0045420 and the AWB ioctls
 * 0xc0045423..26 do not exist in the stock dispatcher (they answer -ENOTTY there as here).  While ta_custom_en is set the vendor AE
 * still computes the statistics (tisp_ae_algorithm), skips its own EV allocation and completes ae_algo_comp at the end of
 * tisp_ae_calc_process: that is how the library is woken (translated chain, vae_tisp_ae_calc_process).
 * tisp_ae_algo_init / tisp_ae_algo_handle / tisp_ae_algo_deinit_internal are translated from the stock module like the rest of the chain.
 * Differences: the info block is kzalloc'ed (stock: kmalloc-2048 cache) and cleared after close (stock leaves the freed pointer, a second close
 * freed it twice); a get/close race and a get without open answer -EINVAL (stock dereferences NULL); the interrupted wait returns the error
 * (stock carries on); the exposure words of the info block are the live ones (see t41_ae_algo_get).
 *
 * Extra beyond the vendor (Lu-Fi/openimp, "AE algorithm library released when its client dies"): the stock module has no tx_isp_release hook for
 * the library, a killed client leaves it registered and every later open answers EBUSY until the module is reloaded.  Here the file that
 * registered the library is remembered and tx_isp_release unregisters it (t41_ae_algo_release: the same steps as the close).  Locking protocol as
 * the T41 AWB library (tx_isp_t41_awb_algo.h): t41_ae_algo_lock guards the registration, open, close, result and the part of a get between its
 * wake-up and copy_to_user; a get without a registered library answers -EINVAL at once; the unregister wakes every waiter (complete_all), frees the
 * info block once and clears the pointer, so a close followed by the release (or the reverse) frees nothing twice; the completion is initialised
 * once.  Without a registered library nothing changes (vendor-identical).
 */
#define T41_AE_ALGO_COOKIE	0x336acU
#define T41_AE_ALGO_INFO_BYTES	2002U

#define T41_AE_ALGO_COMP	((struct completion *)(void *)ae_algo_comp_storage)

/* chain / hardware hooks, defined below the protocol block (the host test brings its own) */
static int t41_ae_algo_hw_precheck(const u32 *u);			/* no side effects: errors the open answers before it allocates */
static int t41_ae_algo_hw_register(u32 *u);				/* tisp_ae_algo_init(ch, 1, ...), the init attribute into u */
static void t41_ae_algo_hw_unregister(u32 ch);				/* tisp_ae_algo_deinit + tisp_ae_algo_init(ch, 0, 0) */
static int t41_ae_algo_hw_fill(unsigned char *info_blk);		/* statistics + exposure into the block, -EINVAL if the AE is gone */
static int t41_ae_algo_hw_set(u32 *u);					/* tisp_ae_algo_handle, -EINVAL if no custom AE is active */

/* T41-AE-ALGO-PROTOCOL-BEGIN */
static unsigned char *t41_ae_algo_info;		/* non-NULL = a library is registered */
static uintptr_t t41_ae_algo_owner;		/* the file that registered it (release hook) */
static bool t41_ae_algo_comp_ready;
static DEFINE_MUTEX(t41_ae_algo_lock);
static u32 t41_ae_algo_gets, t41_ae_algo_sets;

/* t41_ae_algo_lock held.  Unregister: stop the chain, free the info block once, wake every waiter. */
static void t41_ae_algo_unregister_locked(void)
{
	unsigned char *blk = t41_ae_algo_info;

	if (!blk)
		return;
	t41_ae_algo_hw_unregister(0);
	t41_ae_algo_info = NULL;
	t41_ae_algo_owner = 0;
	if (t41_ae_algo_comp_ready)
		complete_all(T41_AE_ALGO_COMP);	/* a get-handle waiting for the next frame leaves with -EINVAL */
	kfree(blk);
}

static int t41_ae_algo_open(uintptr_t file, u32 user)
{
	u32 u[34];
	unsigned char *info_blk;
	int ret;

	if (!user)
		return -EFAULT;
	if (private_copy_from_user(u, (const void __user *)(uintptr_t)user, sizeof(u)))
		return -EFAULT;
	ret = t41_ae_algo_hw_precheck(u);
	if (ret)
		return ret;
	info_blk = kzalloc(2048, GFP_KERNEL);
	if (!info_blk)
		return -ENOMEM;
	mutex_lock(&t41_ae_algo_lock);
	if (t41_ae_algo_info) {			/* already open: stock would leak the old block */
		mutex_unlock(&t41_ae_algo_lock);
		kfree(info_blk);
		return -EBUSY;
	}
	ret = t41_ae_algo_hw_register(u);
	if (ret) {
		mutex_unlock(&t41_ae_algo_lock);
		kfree(info_blk);
		return ret;
	}
	/* The recovered code writes done at +0 and initialises the wait queue
	 * at +4; the total size may differ on a mainline kernel (k7 patch 0046).
	 * The OEM 4.4 layout is still pinned to its 16-byte slot. */
	BUILD_BUG_ON(offsetof(struct completion, done) != 0U);
	BUILD_BUG_ON(offsetof(struct completion, wait) != 4U);
#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 0, 0)
	BUILD_BUG_ON(sizeof(struct completion) != 16U);
#endif
	if (!t41_ae_algo_comp_ready) {		/* once: a completion with a waiter must never be initialised again */
		init_completion(T41_AE_ALGO_COMP);
		t41_ae_algo_comp_ready = true;
	}
	T41_AE_ALGO_COMP->done = 0;		/* a new library starts without a pending frame */
	t41_ae_algo_gets = t41_ae_algo_sets = 0;
	t41_ae_algo_owner = file;
	t41_ae_algo_info = info_blk;
	if (private_copy_to_user((void __user *)(uintptr_t)user, u, sizeof(u))) {
		isp_printf(2, "[%s %d] [ %s:%d ] copy to user error\n", "tx_isp_set_ae_algo_open", 1627, "tx_isp_set_ae_algo_open", 1627);
		t41_ae_algo_unregister_locked();	/* the client never learns it is registered: do not keep the library */
		mutex_unlock(&t41_ae_algo_lock);
		return -EFAULT;
	}
	mutex_unlock(&t41_ae_algo_lock);
	return 0;
}

static int t41_ae_algo_close(u32 user)
{
	u32 u[2];

	if (!user || private_copy_from_user(u, (const void __user *)(uintptr_t)user, sizeof(u)))
		return -EFAULT;
	if (u[1] >= 1U)
		return -EINVAL;
	mutex_lock(&t41_ae_algo_lock);
	t41_ae_algo_unregister_locked();	/* a repeated close frees nothing */
	mutex_unlock(&t41_ae_algo_lock);
	return 0;
}

static int t41_ae_algo_get(u32 user)
{
	unsigned char *info_blk;
	int ret;

	if (!user)
		return -EFAULT;
	mutex_lock(&t41_ae_algo_lock);
	ret = t41_ae_algo_info ? 0 : -EINVAL;	/* no library registered: nothing would ever complete */
	mutex_unlock(&t41_ae_algo_lock);
	if (ret)
		return ret;
	ret = private_wait_for_completion_interruptible(T41_AE_ALGO_COMP);
	if (ret)
		return ret;
	mutex_lock(&t41_ae_algo_lock);
	info_blk = t41_ae_algo_info;
	if (!info_blk) {			/* closed while waiting */
		mutex_unlock(&t41_ae_algo_lock);
		return -EINVAL;
	}
	ret = t41_ae_algo_hw_fill(info_blk);
	if (ret) {
		mutex_unlock(&t41_ae_algo_lock);
		return ret;
	}
	t41_ae_algo_gets++;
	ret = private_copy_to_user((void __user *)(uintptr_t)user, info_blk, T41_AE_ALGO_INFO_BYTES) ? -EFAULT : 0;
	mutex_unlock(&t41_ae_algo_lock);
	return ret;
}

static int t41_ae_algo_set(u32 user)
{
	u32 u[14];
	int ret;

	if (!user || private_copy_from_user(u, (const void __user *)(uintptr_t)user, sizeof(u)))
		return -EFAULT;
	if (u[1] >= 1U)
		return -EINVAL;
	mutex_lock(&t41_ae_algo_lock);
	if (!t41_ae_algo_info) {		/* a late result after the close */
		mutex_unlock(&t41_ae_algo_lock);
		return -EINVAL;
	}
	ret = t41_ae_algo_hw_set(u);
	if (!ret)
		t41_ae_algo_sets++;
	mutex_unlock(&t41_ae_algo_lock);
	return ret;
}

/* tx_isp_release hook: the file that registered the library is going away (killed client) */
static void t41_ae_algo_release(uintptr_t file)
{
	mutex_lock(&t41_ae_algo_lock);
	if (t41_ae_algo_info && t41_ae_algo_owner == file)
		t41_ae_algo_unregister_locked();
	mutex_unlock(&t41_ae_algo_lock);
}

static int t41_ioctl_ae_algo(uintptr_t file, uint32_t cmd, uint32_t user_arg)
{
	switch (cmd) {
	case 0xc004541bU: return t41_ae_algo_get(user_arg);
	case 0xc004541cU: return t41_ae_algo_set(user_arg);
	case 0xc004541dU: return t41_ae_algo_open(file, user_arg);
	case 0xc004541eU: return t41_ae_algo_close(user_arg);
	}
	return -ENOTTY;
}
/* T41-AE-ALGO-PROTOCOL-END */

/* ---- chain side ---- */

static unsigned char *t41_ae_algo_core(void)
{
	unsigned char *core = (unsigned char *)(uintptr_t)*(u32 *)(void *)g_ispcore;

	if (!t41_kernel_data_ptr(core))
		core = (unsigned char *)(uintptr_t)ispcore_sd;
	return t41_kernel_data_ptr(core) ? core : NULL;
}

static unsigned char *t41_ae_algo_attr(unsigned char *core, u32 ch)
{
	unsigned char *attr = (unsigned char *)(uintptr_t)*(u32 *)(void *)(core + 360 + ch * 96);

	return t41_kernel_data_ptr(attr) ? attr : NULL;
}

static u32 t41_ae_algo_exp2(u32 v)
{
	u32 frame[8] __aligned(8) = { 0 };

	return (u32)vae_tisp_math_exp2(v, 16, 10, 0, (u32)(uintptr_t)frame);
}

static int t41_ae_algo_hw_precheck(const u32 *u)
{
	unsigned char *core, *attr;
	u32 ch, *aei;

	if (u[0] != T41_AE_ALGO_COOKIE) {
		isp_printf(2, "[%s %d] [ %s:%d ] Ae Algo Function register version error\n", "tx_isp_set_ae_algo_open", 1571, "tx_isp_set_ae_algo_open", 1571);
		return -EPERM;
	}
	ch = u[1];
	if (ch >= 1U)				/* the stock module has one channel */
		return -EINVAL;
	if (t41_vendor_ae <= 0)			/* the safe AE controller has no statistics event for a library */
		return -EOPNOTSUPP;
	core = t41_ae_algo_core();
	attr = core ? t41_ae_algo_attr(core, ch) : NULL;
	if (!core || !attr)
		return -EPERM;
	aei = (u32 *)(uintptr_t)ae_info[ch];
	if (!t41_kernel_data_ptr(aei) || !t41_kernel_data_ptr((void *)(uintptr_t)aei[0]) ||
	    !t41_kernel_data_ptr((void *)(uintptr_t)aei[1]))
		return -ENODEV;
	return 0;
}

/* t41_ae_algo_lock held, hw_precheck passed */
static int t41_ae_algo_hw_register(u32 *u)
{
	u32 frame[8] __aligned(8) = { 0 };
	unsigned char *core, *attr, *state;
	u32 ch = u[1], *aei;

	core = t41_ae_algo_core();
	attr = core ? t41_ae_algo_attr(core, ch) : NULL;
	aei = (u32 *)(uintptr_t)ae_info[ch];
	if (!core || !attr || !t41_kernel_data_ptr(aei) || !t41_kernel_data_ptr((void *)(uintptr_t)aei[1]))
		return -ENODEV;
	state = (unsigned char *)(uintptr_t)aei[1];
	{
		/* stock keeps the realized exposure in AE state +8608.. only while the internal AE runs (api_ae_get_exprinfo_attr
		 * copies ae_cache +576..+607 there); seed it so the first info block shows the live exposure */
		unsigned char *cache = (unsigned char *)(uintptr_t)*(u32 *)(void *)(ae_cache + ch * 4);

		if (t41_kernel_data_ptr(cache))
			memcpy(state + 8608, cache + 576, 32);
	}
	vae_tisp_ae_algo_init(ch, 1, (u32)(uintptr_t)u, 0, (u32)(uintptr_t)frame);
	u[27] = *(u32 *)(void *)(core + ch * 96 + 376);
	u[3] = *(u32 *)(void *)(attr + 176);
	u[4] = t41_ae_algo_exp2(*(u32 *)(void *)(attr + 160));
	u[5] = t41_ae_algo_exp2(*(u32 *)(void *)(attr + 164));
	u[15] = *(u32 *)(void *)(attr + 272);
	u[16] = t41_ae_algo_exp2(*(u32 *)(void *)(attr + 280));
	u[17] = t41_ae_algo_exp2(*(u32 *)(void *)(attr + 308));
	if (*(u32 *)(void *)(core + (ch + 118) * 4) != 0) {	/* WDR */
		u[6] = system_reg_read(8228) & 0xffff;
		u[18] = system_reg_read(8240) & 0xffff;
	} else {
		u[6] = system_reg_read(0x8000) & 0xffff;
	}
	return 0;
}

static void t41_ae_algo_hw_unregister(u32 ch)
{
	u32 frame[8] __aligned(8) = { 0 };

	vae_tisp_ae_algo_deinit_internal(ch, 0, 0, 0, (u32)(uintptr_t)frame);
	vae_tisp_ae_algo_init(ch, 0, 0, 0, (u32)(uintptr_t)frame);
}

/* t41_ae_algo_lock held, info_blk non-NULL */
static int t41_ae_algo_hw_fill(unsigned char *info_blk)
{
	u32 ei[16];
	unsigned char *core, *attr, *cache, *state;
	u32 *aei;
	int k;

	core = t41_ae_algo_core();
	attr = core ? t41_ae_algo_attr(core, 0) : NULL;
	aei = (u32 *)(uintptr_t)ae_info[0];
	if (!core || !attr || !t41_kernel_data_ptr(aei) || !t41_kernel_data_ptr((void *)(uintptr_t)aei[1]))
		return -EINVAL;
	state = (unsigned char *)(uintptr_t)aei[1];
	cache = (unsigned char *)(uintptr_t)*(u32 *)(void *)(ae_cache + 0);
	memset(info_blk + 8, 0, TX_ISP_TUNING_T41_AE_STATS_BYTES + 60U);
	t41_ae_stats_to(0, info_blk + 8, 0);
	/* exposure words: the library's last answer (state +8608.., stock api_ae_get_exprinfo_attr) while it controls the AE.  Until it has changed
	 * something the state is empty: the exposure the sensor runs with is used (below) */
	if (!*(u32 *)(void *)(state + 8608)) {		/* no exposure known yet (the library has not changed anything) */
		if (t41_kernel_data_ptr(cache) && *(u32 *)(void *)(cache + 576))
			memcpy(state + 8608, cache + 576, 32);
		else {
			/* the library registers before the first stream, so the internal AE never ran: the sensor runs on the exposure its driver
			 * started with (video attr +176 integration time, +160 / +164 the log2 gains: the values tisp_ae_algo_init hands the library) */
			u32 st[8] = { 0 };

			st[0] = *(u32 *)(void *)(attr + 176);
			st[1] = t41_ae_algo_exp2(*(u32 *)(void *)(attr + 160));
			st[2] = t41_ae_algo_exp2(*(u32 *)(void *)(attr + 164));
			st[3] = 1024;
			st[4] = *(u32 *)(void *)(attr + 272);
			st[5] = t41_ae_algo_exp2(*(u32 *)(void *)(attr + 280));
			st[6] = t41_ae_algo_exp2(*(u32 *)(void *)(attr + 308));
			st[7] = 1024;
			memcpy(state + 8608, st, 32);
		}
	}
	memcpy(ei, state + 8608, 32);
	{
		u32 w[14];

		w[0] = ei[0]; w[1] = ei[1]; w[2] = ei[2]; w[3] = ei[3];
		w[4] = ei[4]; w[5] = ei[5]; w[6] = ei[6]; w[7] = ei[7];
		w[8] = *(u32 *)(void *)(core + 472);
		w[9] = *(u16 *)(void *)(attr + 180);
		w[10] = *(u16 *)(void *)(attr + 182);
		w[11] = *(u32 *)(void *)(core + 376);
		w[12] = *(u32 *)(void *)(core + 368);
		w[13] = *(u32 *)(void *)(core + 372);
		for (k = 0; k < 14; k++)
			memcpy(info_blk + 1946 + 4 * k, &w[k], 4);
	}
	return 0;
}

/* t41_ae_algo_lock held, a library is registered */
static int t41_ae_algo_hw_set(u32 *u)
{
	u32 frame[8] __aligned(8) = { 0 };
	u32 *aei = (u32 *)(uintptr_t)ae_info[u[1]];

	if (!vae_ta_custom_en[u[1]])
		return -EINVAL;
	/* beyond vendor (#2159): after tisp_ae_deinit ae_info[ch] is freed / 0; stock tisp_ae_algo_handle loads +4 unchecked */
	if (!t41_kernel_data_ptr(aei) || !t41_kernel_data_ptr((void *)(uintptr_t)aei[1]))
		return -EINVAL;
	vae_tisp_ae_algo_handle(u[1], (u32)(uintptr_t)u, 0, 0, (u32)(uintptr_t)frame);
	return 0;
}

#endif
