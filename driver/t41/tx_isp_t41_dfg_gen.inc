/* T41 vendor defog chain, hand-maintained since 2026-12-15 (openimp #539 / #1480).
 * Started as the output of tools/t41_vae/gen_defog.sh (one C statement per instruction of the H20250310a
 * tx-isp-t41.ko, SDK build with symbols); the generator is retired for this file and must not
 * overwrite it.  Functions are rewritten one by one into readable C (tx_isp_t41_dfg_c.inc, list
 * tools/t41_vae/c_functions_dfg.txt), each proven against the vendor module (tools/ko_emu/oracle_t41_dfg_c.py,
 * oracle_t41_vae_direct_1480.py --defog).  Bodies still in register form (a0.., vframe, L_xx labels)
 * are the not yet rewritten rest. */
u64 vae_tisp_defog_init(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_deinit(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_process(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_interrupt_static(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_ev_update(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_wdr_en(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_dn_params_refresh(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_param_array_get(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_param_array_set(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_api_set_strength(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_api_get_strength(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_strength_itp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_s_defog_ratio(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_pm_get_regsize(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_pm_suspend(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_pm_resume(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_defog_count_weight35abc(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_interp_trans_k(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_update_reg_para2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_write_reg_para1(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_write_reg_para2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_write_reg_para3(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_Tiziano_defog_soft(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_update_trans_k(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_get_data(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_dfg_array_cmp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_defog_wei_interpcot(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_img_filter25(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_img_filter9(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
u64 vae_tisp_defog_max_filter(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp);
#include "tx_isp_t41_dfg_c.inc"

/* OEM tisp_defog_init (.text+0x48bd8, 387 insns, frame 88) */
u64 noinline vae_tisp_defog_init(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[23] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	vf_sw((sp + 80U), s8);
	vf_sw((sp + 72U), s6);
	vf_sw((sp + 64U), s4);
	vf_sw((sp + 52U), s1);
	vf_sw((sp + 84U), ra);
	vf_sw((sp + 76U), s7);
	vf_sw((sp + 68U), s5);
	vf_sw((sp + 60U), s3);
	vf_sw((sp + 56U), s2);
	vf_sw((sp + 48U), s0);
	s4 = a0;
	s8 = 0;
	s1 = 0;
	s3 = vae_lw((a1 + (u32)0), 298000U);
	s2 = vae_lw((a1 + (u32)4), 298004U);
	a0 = (u32)60;
	a1 = (u32)208;
	s8 = s8 + ((u32)(uintptr_t)vae_x_private_kmalloc + 0U);
	s6 = s4 << 2;
	tg = s8; s1 = s1 + ((u32)(uintptr_t)(dfg_bss) + 240U); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298024U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = s6 + s1;
	c = (v0 != 0); vae_sw((v1 + (u32)0), v0, 298040U); if (c) goto L_88;
	a2 = 0;
	a1 = 0;
	v0 = 0;
	a3 = (u32)1850;
	a2 = a2 + ((u32)(uintptr_t)dfg_rodata + 8320U);
	a1 = a1 + ((u32)(uintptr_t)vae_str);
	v0 = v0 + ((u32)(uintptr_t)vae_x_isp_printf + 0U);
	tg = v0; a0 = (u32)2; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298072U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
L_88:
	a1 = (u32)208;
	tg = s8; a0 = (u32)8192; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298084U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	s5 = v0;
	c = (s5 == 0); v0 = (u32)-1; if (c) goto L_5b4;
	s7 = 32768U << 16;
	a2 = s5 + s7;
	s0 = 0;
	a1 = a2;
	s0 = s0 + ((u32)(uintptr_t)vae_x_system_reg_write + 0U);
	a0 = (u32)49808;
	tg = s0; vf_sw((sp + 40U), a2); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298128U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s7 + (u32)2048;
	a1 = s5 + a1;
	tg = s0; a0 = (u32)49812; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298144U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s7 + (u32)4096;
	a1 = s5 + a1;
	tg = s0; a0 = (u32)49816; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298160U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s7 + (u32)6144;
	a1 = s5 + a1;
	a0 = (u32)49820;
	tg = s0; s7 = s1 + s6; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298180U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)3;
	tg = s0; a0 = (u32)49804; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298192U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s7 + (u32)0), 298200U);
	v1 = (u32)4;
	a0 = 1U << 16;
	vae_sw((v0 + (u32)0), v1, 298212U);
	v1 = vae_lw((s7 + (u32)0), 298216U);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)(tparamsP_storage) + 0U);
	vae_sw((v1 + (u32)4), s5, 298228U);
	v0 = v0 + s6;
	v0 = vae_lw((v0 + (u32)0), 298236U);
	a2 = vf_lw((sp + 40U));
	a0 = a0 + (u32)15052;
	v0 = v0 + a0;
	vae_sw((v1 + (u32)12), v0, 298252U);
	v0 = (u32)99;
	vae_sw((v1 + (u32)8), a2, 298260U);
	a1 = (u32)208;
	vae_sw((v1 + (u32)24), v0, 298268U);
	a0 = (u32)3948;
	tg = s8; vf_sw((sp + 40U), v1); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298276U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vf_lw((sp + 40U));
	s5 = 0;
	a2 = (u32)3948;
	vae_sw((v1 + (u32)16), v0, 298296U);
	v0 = vae_lw((s7 + (u32)0), 298300U);
	s5 = s5 + ((u32)(uintptr_t)vae_x_memset + 0U);
	a1 = 0U;
	tg = s5; a0 = vae_lw((v0 + (u32)16), 298316U); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298312U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vae_lw((s7 + (u32)0), 298320U);
	a1 = (u32)208;
	a0 = (u32)220;
	tg = s8; vf_sw((sp + 40U), v1); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298332U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vf_lw((sp + 40U));
	a2 = (u32)220;
	a1 = 0U;
	vae_sw((v1 + (u32)20), v0, 298352U);
	v0 = vae_lw((s7 + (u32)0), 298356U);
	s8 = 0;
	s8 = s8 + ((u32)(uintptr_t)vae_x_private_vmalloc + 0U);
	tg = s5; a0 = vae_lw((v0 + (u32)20), 298372U); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298368U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vae_lw((s7 + (u32)0), 298376U);
	a0 = (u32)360;
	tg = s8; vf_sw((sp + 40U), v1); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298384U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vf_lw((sp + 40U));
	a0 = (u32)180;
	vae_sw((v1 + (u32)52), v0, 298400U);
	v1 = vae_lw((s7 + (u32)0), 298404U);
	tg = s8; vf_sw((sp + 40U), v1); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298408U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vf_lw((sp + 40U));
	t1 = vae_lw((s7 + (u32)0), 298420U);
	vae_sw((v1 + (u32)56), v0, 298424U);
	v0 = (u32)1080;
	vae_sw((t1 + (u32)40), 0U, 298432U);
	vae_sw((t1 + (u32)28), s2, 298436U);
	vae_sw((t1 + (u32)32), s3, 298440U);
	c = (s2 != v0); vae_sw((t1 + (u32)36), 0U, 298448U); if (c) goto L_208;
	v0 = (u32)1920;
	c = (s3 == v0); s7 = (u32)1; if (c) goto L_5e4;
L_208:
	v0 = (u32)((s32)s2 >> 1);
	v1 = (u32)10;
	acc = vae_divs(v0, v1, 298472U);
	a3 = (u32)18;
	t5 = 32768U << 16;
	s7 = 0U;
	v1 = (u32)acc;
	v0 = v1 << 1;
	v1 = (u32)((s32)s3 >> 1);
	s8 = (u32)(acc >> 32);
	a1 = v0 + (u32)2;
	acc = vae_divs(v1, a3, 298508U);
	v1 = (u32)acc;
	v1 = v1 << 1;
	a2 = v1 + (u32)2;
	a3 = (u32)(acc >> 32);
	t0 = (u32)((s32)a1 * (s32)a2);
	t3 = t0 >> 1;
	t3 = t3 + t5;
	a1 = (u32)((s32)a1 * (s32)v1);
	a2 = (u32)((s32)a2 * (s32)v0);
	t2 = a1 >> 1;
	t2 = t2 + t5;
	t4 = (u32)((s32)v0 * (s32)v1);
	acc = vae_divu(t3, t0, 298560U);
	a0 = t4 >> 1;
	a0 = a0 + t5;
	t3 = (u32)acc;
	acc = vae_divu(t2, a1, 298576U);
	t2 = a2 >> 1;
	t2 = t2 + t5;
	a1 = (u32)acc;
	acc = vae_divu(t2, a2, 298592U);
	t2 = t0 < (u32)8193;
	a2 = (u32)acc;
	acc = vae_divu(a0, t4, 298604U);
	c = (t2 != 0); a0 = (u32)acc; if (c) goto L_2b8;
	t4 = t0 < (u32)16385;
	c = (t4 != 0); s7 = (u32)1; if (c) goto L_2b8;
	s7 = (u32)32768;
	s7 = s7 < t0;
	s7 = s7 + (u32)2;
L_2b8:
	t0 = vae_lw((t1 + (u32)16), 298640U);
	v0 = v0 << 16;
	vf_sw((sp + 40U), a3);
	vae_sw((t0 + (u32)2160), t3, 298652U);
	t0 = vae_lw((t1 + (u32)16), 298656U);
	vae_sw((t0 + (u32)2164), a1, 298660U);
	a1 = vae_lw((t1 + (u32)16), 298664U);
	vae_sw((a1 + (u32)2168), a2, 298668U);
	a1 = vae_lw((t1 + (u32)16), 298672U);
	vae_sw((a1 + (u32)2172), a0, 298676U);
	a0 = vae_lw((t1 + (u32)16), 298680U);
	a1 = 255U << 16;
	v0 = v0 & a1;
	vae_sb((a0 + (u32)2455), s8, 298692U);
	a0 = vae_lw((t1 + (u32)16), 298696U);
	a1 = v1 & 255U;
	a1 = v0 | a1;
	vae_sb((a0 + (u32)2456), a3, 298708U);
	a0 = vae_lw((t1 + (u32)16), 298712U);
	vae_sb((a0 + (u32)2457), s7, 298716U);
	tg = s0; a0 = (u32)49160; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298720U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a3 = vf_lw((sp + 40U));
	a1 = 31U << 16;
	v0 = s8 << 16;
	v0 = v0 & a1;
	a1 = a3 & 31U;
	a1 = v0 | a1;
	tg = s0; a0 = (u32)49164; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298752U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = 0U;
	tg = s0; a0 = (u32)49172; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298764U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = 0U;
	tg = s0; a0 = (u32)49792; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298776U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s7;
	tg = s0; a0 = (u32)49796; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298788U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)2;
	tg = s0; a0 = (u32)49804; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298800U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)3;
	tg = s0; a0 = (u32)49156; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298812U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = s1 + s6;
	a0 = vae_lw((v0 + (u32)0), 298824U);
	a3 = vae_lw((a0 + (u32)12), 298828U);
	a2 = vae_lbu((a3 + (u32)461), 298832U);
	v1 = vae_lbu((a3 + (u32)625), 298836U);
	t0 = vae_lbu((a3 + (u32)624), 298840U);
	v0 = vae_lbu((a3 + (u32)627), 298844U);
	a1 = vae_lbu((a3 + (u32)626), 298848U);
	vae_sb((a0 + (u32)44), a2, 298852U);
	a0 = (u32)128;
	c = (a2 != a0); v1 = v1 << 8; if (c) goto L_3b4;
	v1 = v1 | t0;
	c = (v1 != s3); v0 = v0 << 8; if (c) goto L_3b4;
	v0 = v0 | a1;
	c = (v0 == s2); v0 = 0; if (c) goto L_430;
L_3b4:
	v0 = a3 + (u32)590;
	vf_sw((sp + 36U), v0);
	v0 = a3 + (u32)558;
	vf_sw((sp + 32U), v0);
	v0 = a3 + (u32)526;
	vf_sw((sp + 28U), v0);
	v0 = a3 + (u32)494;
	vf_sw((sp + 24U), v0);
	v0 = a3 + (u32)462;
	vf_sw((sp + 20U), v0);
	v0 = a3 + (u32)52;
	vf_sw((sp + 16U), v0);
	v0 = 0;
	a1 = s3;
	a0 = s2;
	v0 = v0 + ((u32)(uintptr_t)vae_defog_count_weight35abc + 0U);
	tg = v0; a3 = a3 + (u32)4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 298956U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = s1 + s6;
	v0 = vae_lw((v0 + (u32)0), 298968U);
	v1 = vae_lw((v0 + (u32)12), 298972U);
	vae_sb((v1 + (u32)624), s3, 298976U);
	v1 = vae_lw((v0 + (u32)12), 298980U);
	s3 = (u32)((s32)s3 >> 8);
	vae_sb((v1 + (u32)625), s3, 298988U);
	v1 = vae_lw((v0 + (u32)12), 298992U);
	vae_sb((v1 + (u32)626), s2, 298996U);
	v0 = vae_lw((v0 + (u32)12), 299000U);
	s2 = (u32)((s32)s2 >> 8);
	vae_sb((v0 + (u32)627), s2, 299008U);
	v0 = 0;
L_430:
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para1 + 0U);
	tg = v0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299020U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = s1 + s6;
	v1 = vae_lw((v0 + (u32)0), 299032U);
	v0 = vae_lw((v1 + (u32)12), 299036U);
	a0 = vae_lbu((v0 + (u32)622), 299040U);
	c = (a0 != 0);  if (c) goto L_45c;
	v1 = vae_lw((v1 + (u32)24), 299052U);
	vae_sw((v0 + (u32)0), v1, 299056U);
L_45c:
	s1 = s1 + s6;
	v0 = vae_lw((s1 + (u32)0), 299064U);
	a1 = vae_lw((v0 + (u32)12), 299068U);
	v0 = a1 + (u32)180;
	a0 = vae_lw((a1 + (u32)0), 299076U);
	vf_sw((sp + 28U), v0);
	v0 = a1 + (u32)716;
	vf_sw((sp + 24U), v0);
	v0 = a1 + (u32)707;
	vf_sw((sp + 20U), v0);
	v0 = a1 + (u32)698;
	vf_sw((sp + 16U), v0);
	v0 = 0;
	a3 = a1 + (u32)689;
	a2 = a1 + (u32)680;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_interp_trans_k + 0U);
	tg = v0; a1 = a1 + (u32)644; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299124U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_update_reg_para2 + 0U);
	tg = v0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299140U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para2 + 0U);
	tg = v0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299156U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s1 + (u32)0), 299164U);
	a2 = (u32)180;
	a1 = (u32)128;
	a0 = vae_lw((v0 + (u32)16), 299176U);
	tg = s5; a0 = a0 + (u32)2458; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299180U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s1 + (u32)0), 299188U);
	a2 = (u32)180;
	a1 = (u32)128;
	a0 = vae_lw((v0 + (u32)16), 299200U);
	tg = s5; a0 = a0 + (u32)2638; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299204U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s1 + (u32)0), 299212U);
	a2 = (u32)180;
	a1 = (u32)128;
	a0 = vae_lw((v0 + (u32)16), 299224U);
	tg = s5; a0 = a0 + (u32)2818; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299228U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s1 + (u32)0), 299236U);
	a2 = (u32)180;
	a1 = 0U;
	a0 = vae_lw((v0 + (u32)16), 299248U);
	tg = s5; a0 = a0 + (u32)2998; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299252U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para3 + 0U);
	tg = v0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299268U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)42;
	a1 = (u32)((s32)s4 * (s32)a1);
	a2 = 0;
	v0 = 0;
	a2 = a2 + ((u32)(uintptr_t)vae_tisp_defog_interrupt_static + 0U);
	a0 = s4;
	v0 = v0 + ((u32)(uintptr_t)vae_x_system_irq_func_set + 0U);
	tg = v0; a1 = a1 + (u32)10; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299304U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = 0;
	v0 = 0;
	a2 = a2 + ((u32)(uintptr_t)vae_tisp_defog_process + 0U);
	a1 = (u32)3;
	v0 = v0 + ((u32)(uintptr_t)vae_x_tisp_event_set_cb + 0U);
	tg = v0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299332U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = 8226U << 16;
	a0 = (u32)812;
	tg = s0; a1 = a1 + (u32)2050; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299348U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v1 = 0;
	v0 = v0 + ((u32)(uintptr_t)(dfg_tpm_cb) + 0U);
	v1 = v1 + ((u32)(uintptr_t)vae_tisp_defog_pm_get_regsize + 0U);
	vae_sw((v0 + (u32)120), v1, 299372U);
	v1 = 0;
	v1 = v1 + ((u32)(uintptr_t)vae_tisp_defog_pm_suspend + 0U);
	vae_sw((v0 + (u32)124), v1, 299384U);
	v1 = 0;
	v1 = v1 + ((u32)(uintptr_t)vae_tisp_defog_pm_resume + 0U);
	vae_sw((v0 + (u32)128), v1, 299396U);
	v0 = 0U;
L_5b4:
	ra = vf_lw((sp + 84U));
	s8 = vf_lw((sp + 80U));
	s7 = vf_lw((sp + 76U));
	s6 = vf_lw((sp + 72U));
	s5 = vf_lw((sp + 68U));
	s4 = vf_lw((sp + 64U));
	s3 = vf_lw((sp + 60U));
	s2 = vf_lw((sp + 56U));
	s1 = vf_lw((sp + 52U));
	s0 = vf_lw((sp + 48U));
	 return ((u64)v1 << 32) | v0;
L_5e4:
	a0 = 2U << 16;
	a0 = a0 | 56514U;
	a3 = (u32)6;
	s8 = 0U;
	v1 = (u32)106;
	v0 = (u32)108;
	a2 = a0 + (u32)-3474;
	a1 = a0 + (u32)-3411;
	c = 1; t3 = a0 + (u32)-6821; if (c) goto L_2b8;
	return ((u64)v1 << 32) | v0;
}

/* OEM defog_count_weight35abc (.text+0x44f48, 516 insns, frame 440) */
u64 noinline vae_defog_count_weight35abc(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[111] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = vd_lw((csp + 20U), 282444U);
	vf_sw((sp + 420U), s5);
	vf_sw((sp + 400U), s0);
	vf_sw((sp + 380U), v0);
	v0 = vd_lw((csp + 24U), 282460U);
	s5 = a1;
	s0 = 0;
	vf_sw((sp + 384U), v0);
	v0 = vd_lw((csp + 28U), 282476U);
	a1 = 0;
	s0 = s0 + ((u32)(uintptr_t)vae_x_memcpy + 0U);
	vf_sw((sp + 388U), v0);
	v0 = vd_lw((csp + 32U), 282492U);
	vf_sw((sp + 436U), ra);
	vf_sw((sp + 416U), s4);
	vf_sw((sp + 392U), v0);
	v0 = vd_lw((csp + 36U), 282508U);
	vf_sw((sp + 412U), s3);
	vf_sw((sp + 408U), s2);
	vf_sw((sp + 404U), s1);
	s4 = a2;
	s1 = a0;
	a2 = (u32)48;
	a1 = a1 + ((u32)(uintptr_t)dfg_rodata + 8144U);
	a0 = sp + 272U;
	vf_sw((sp + 432U), s8);
	vf_sw((sp + 428U), s7);
	vf_sw((sp + 424U), s6);
	s3 = a3;
	s2 = vd_lw((csp + 16U), 282560U);
	tg = s0; vf_sw((sp + 396U), v0); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 282564U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = 0;
	a2 = (u32)126;
	a1 = a1 + ((u32)(uintptr_t)dfg_rodata + 8192U);
	tg = s0; a0 = sp + 144U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 282584U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t1 = s1 + (u32)5;
	v0 = (u32)10;
	acc = vae_divu(t1, v0, 282600U);
	t0 = s5 + (u32)9;
	v0 = (u32)18;
	a2 = s3;
	a1 = sp + 272U;
	a3 = s3 + (u32)48;
	t1 = (u32)acc;
	acc = vae_divu(t0, v0, 282628U);
	v0 = t1 << 2;
	v0 = v0 + t1;
	v1 = v0 + (u32)-1;
	t0 = (u32)acc;
	v0 = t0 << 2;
	v0 = v0 + t0;
	s1 = (u32)((s32)s1 * (s32)s5);
	v0 = v0 + (u32)-1;
	vf_sw((sp + 344U), v0);
	v0 = (u32)2025;
	s1 = s1 + (u32)1012;
	s0 = (u32)((s32)t1 * (s32)t0);
	acc = vae_divu(s1, v0, 282680U);
	v0 = (u32)acc;
	v0 = (u32)((s32)v0 * (s32)s4);
	v0 = v0 + (u32)64;
	v0 = v0 >> 7;
L_104:
	a0 = vd_lhu((a1 + (u32)0), 282700U);
	a2 = a2 + (u32)2;
	a1 = a1 + (u32)2;
	a0 = (u32)((s32)a0 * (s32)v0);
	a0 = a0 + (u32)8192;
	a0 = a0 >> 14;
	c = (a2 != a3); vd_sh((a2 + (u32)-2), a0, 282728U); if (c) goto L_104;
	a1 = 0U;
	a2 = (u32)126;
L_12c:
	a0 = sp + 16U;
	a3 = a0 + a1;
	a0 = sp + 144U;
	a0 = a0 + a1;
	a0 = vd_lhu((a0 + (u32)0), 282756U);
	a1 = a1 + (u32)2;
	a0 = (u32)((s32)a0 * (s32)v0);
	a0 = a0 + (u32)4096;
	a0 = a0 >> 13;
	c = (a1 != a2); vd_sh((a3 + (u32)0), a0, 282780U); if (c) goto L_12c;
	v0 = s2;
	a0 = sp + 16U;
	a1 = s2 + (u32)62;
L_164:
	a2 = vd_lhu((a0 + (u32)2), 282796U);
	v0 = v0 + (u32)2;
	a0 = a0 + (u32)4;
	c = (v0 != a1); vd_sh((v0 + (u32)-2), a2, 282812U); if (c) goto L_164;
	v0 = vd_lhu((s3 + (u32)46), 282816U);
	v0 = v0 >> 13;
	c = (v0 == 0); v0 = (u32)8191; if (c) goto L_1b4;
	vd_sh((s3 + (u32)46), v0, 282832U);
	v0 = s3 + (u32)44;
L_190:
	a0 = vd_lhu((v0 + (u32)2), 282840U);
	a1 = vd_lhu((v0 + (u32)0), 282844U);
	a1 = a1 < a0;
	c = (a1 != 0); a0 = a0 + (u32)-1; if (c) goto L_1b4;
	vd_sh((v0 + (u32)0), a0, 282860U);
	v0 = v0 + (u32)-2;
	c = (s3 != v0);  if (c) goto L_190;
L_1b4:
	v0 = vd_lhu((s2 + (u32)60), 282876U);
	v0 = v0 >> 14;
	c = (v0 == 0); s1 = 0; if (c) goto L_1f8;
	v0 = (u32)16383;
	vd_sh((s2 + (u32)60), v0, 282896U);
	v0 = s2 + (u32)58;
L_1d0:
	a0 = vd_lhu((v0 + (u32)2), 282904U);
	a1 = vd_lhu((v0 + (u32)0), 282908U);
	a1 = a1 < a0;
	c = (a1 != 0); s1 = 0; if (c) goto L_1f8;
	a0 = a0 + (u32)-1;
	vd_sh((v0 + (u32)0), a0, 282928U);
	v0 = v0 + (u32)-2;
	c = (s2 != v0);  if (c) goto L_1d0;
L_1f8:
	s1 = s1 + ((u32)(uintptr_t)vae_x_private_kmalloc + 0U);
	a1 = (u32)208;
	a0 = s0;
	vf_sw((sp + 356U), t0);
	vf_sw((sp + 352U), t1);
	tg = s1; vf_sw((sp + 348U), v1); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 282964U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; s8 = v0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 282980U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; s7 = v0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 282996U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; s6 = v0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283012U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; s5 = v0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283028U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; s4 = v0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283044U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; s3 = v0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283060U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; s2 = v0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283076U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; vf_sw((sp + 320U), v0); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283092U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; vf_sw((sp + 324U), v0); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283108U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; vf_sw((sp + 328U), v0); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283124U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; vf_sw((sp + 332U), v0); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283140U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = (u32)208;
	a0 = s0;
	tg = s1; vf_sw((sp + 336U), v0); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283156U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	s1 = 0;
	s1 = s1 + ((u32)(uintptr_t)vae_x_memset + 0U);
	a2 = s0;
	a1 = 0U;
	a0 = s8;
	tg = s1; vf_sw((sp + 340U), v0); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283184U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = s0;
	a1 = 0U;
	tg = s1; a0 = s7; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283200U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = s0;
	a1 = 0U;
	tg = s1; a0 = s6; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283216U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = s0;
	a1 = 0U;
	tg = s1; a0 = s5; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283232U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = s0;
	a1 = 0U;
	tg = s1; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283248U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = s0;
	a1 = 0U;
	tg = s1; a0 = s3; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283264U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = s0;
	a1 = 0U;
	tg = s1; a0 = s2; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283280U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = vf_lw((sp + 320U));
	a1 = 0U;
	tg = s1; a2 = s0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283296U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vf_lw((sp + 348U));
	t1 = vf_lw((sp + 352U));
	t0 = vf_lw((sp + 356U));
	v0 = v1;
	ra = t1 << 1;
	t4 = t0 << 1;
	a1 = 0U;
	t8 = 0U;
	a3 = (u32)63;
	t2 = (u32)63;
L_388:
	v1 = (s32)t8 < (s32)t1;
	c = (v1 != 0); t3 = v0 - ra; if (c) goto L_4b8;
	a1 = vf_lw((sp + 320U));
	v1 = s4;
	a2 = s3;
	v0 = 0U;
L_3a4:
	c = (s0 != v0); a2 = a2 + (u32)1; if (c) goto L_78c;
	a3 = vf_lw((sp + 380U));
	a1 = vf_lw((sp + 324U));
	s1 = 0;
	s1 = s1 + ((u32)(uintptr_t)vae_defog_wei_interpcot + 0U);
	a2 = s8;
	tg = s1; a0 = s0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283400U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a3 = vf_lw((sp + 384U));
	a1 = vf_lw((sp + 328U));
	a2 = s7;
	tg = s1; a0 = s0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283420U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a3 = vf_lw((sp + 388U));
	a1 = vf_lw((sp + 332U));
	a2 = s5;
	tg = s1; a0 = s0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283440U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a3 = vf_lw((sp + 392U));
	a1 = vf_lw((sp + 336U));
	a2 = s6;
	tg = s1; a0 = s0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283460U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a3 = vf_lw((sp + 396U));
	a1 = vf_lw((sp + 340U));
	a2 = s2;
	a0 = s0;
	tg = s1; s0 = 0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283484U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	s0 = s0 + ((u32)(uintptr_t)vae_x_private_kfree + 0U);
	tg = s0; a0 = s8; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283496U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = s7; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283504U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = s6; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283512U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = s5; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283520U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283528U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = s3; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283536U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = s2; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283544U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = vf_lw((sp + 320U)); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283552U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = vf_lw((sp + 324U)); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283560U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = vf_lw((sp + 328U)); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283568U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = vf_lw((sp + 332U)); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283576U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	tg = s0; a0 = vf_lw((sp + 336U)); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 283584U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = vf_lw((sp + 340U));
	ra = vf_lw((sp + 436U));
	s8 = vf_lw((sp + 432U));
	s7 = vf_lw((sp + 428U));
	s6 = vf_lw((sp + 424U));
	s5 = vf_lw((sp + 420U));
	s4 = vf_lw((sp + 416U));
	s3 = vf_lw((sp + 412U));
	s2 = vf_lw((sp + 408U));
	s1 = vf_lw((sp + 404U));
	t9 = s0;
	s0 = vf_lw((sp + 400U));
	tg = t9;  return vae_call(tg, a0, a1, a2, a3, csp, 283640U);
L_4b8:
	t6 = t3 - ra;
	t9 = (u32)((s32)v0 * (s32)v0);
	t7 = vf_lw((sp + 344U));
	v1 = 0U;
	t3 = (u32)((s32)t3 * (s32)t3);
	t6 = (u32)((s32)t6 * (s32)t6);
L_4d0:
	a0 = (s32)v1 < (s32)t0;
	c = (a0 != 0); t5 = (u32)((s32)t7 * (s32)t7); if (c) goto L_4ec;
	a1 = a1 + t0;
	t8 = t8 + (u32)1;
	c = 1; v0 = v0 + (u32)-2; if (c) goto L_388;
L_4ec:
	a0 = t7 - t4;
	a2 = a0 - t4;
	a0 = (u32)((s32)a0 * (s32)a0);
	s1 = t9 + t5;
	s1 = s1 + (u32)32;
	s1 = (u32)((s32)s1 >> 6);
	vf_sw((sp + 348U), s1);
	a2 = (u32)((s32)a2 * (s32)a2);
	s1 = t9 + a0;
	s1 = s1 + (u32)32;
	s1 = (u32)((s32)s1 >> 6);
	vf_sw((sp + 352U), s1);
	s1 = t9 + a2;
	s1 = s1 + (u32)32;
	s1 = (u32)((s32)s1 >> 6);
	vf_sw((sp + 356U), s1);
	s1 = t3 + t5;
	s1 = s1 + (u32)32;
	s1 = (u32)((s32)s1 >> 6);
	a2 = t3 + a2;
	t5 = t6 + t5;
	vf_sw((sp + 360U), s1);
	a2 = a2 + (u32)32;
	s1 = t3 + a0;
	a0 = t6 + a0;
	a2 = (u32)((s32)a2 >> 6);
	s1 = s1 + (u32)32;
	t5 = t5 + (u32)32;
	a0 = a0 + (u32)32;
	a0 = (u32)((s32)a0 >> 6);
	s1 = (u32)((s32)s1 >> 6);
	vf_sw((sp + 368U), a2);
	a2 = (u32)((s32)t5 >> 6);
	vf_sw((sp + 372U), a2);
	vf_sw((sp + 376U), a0);
	vf_sw((sp + 364U), s1);
	a2 = sp + 16U;
	a0 = 0U;
L_584:
	t5 = vd_lhu((a2 + (u32)0), 283852U);
	s1 = vf_lw((sp + 348U));
	t5 = s1 < t5;
	c = (t5 == 0); a0 = a0 + (u32)1; if (c) goto L_70c;
	a0 = a0 + (u32)-1;
	a2 = a1 + v1;
	a2 = s8 + a2;
	a0 = t2 - a0;
	vd_sb((a2 + (u32)0), a0, 283888U);
	a0 = 0U;
L_5b0:
	a2 = sp + 16U;
L_5b4:
	t5 = vd_lhu((a2 + (u32)0), 283900U);
	s1 = vf_lw((sp + 352U));
	t5 = s1 < t5;
	c = (t5 == 0); a0 = a0 + (u32)1; if (c) goto L_71c;
	a0 = a0 + (u32)-1;
	a2 = a1 + v1;
	a2 = s7 + a2;
	a0 = t2 - a0;
	vd_sb((a2 + (u32)0), a0, 283936U);
	a0 = 0U;
L_5e0:
	a2 = sp + 16U;
L_5e4:
	t5 = vd_lhu((a2 + (u32)0), 283948U);
	s1 = vf_lw((sp + 356U));
	t5 = s1 < t5;
	c = (t5 == 0); a0 = a0 + (u32)1; if (c) goto L_72c;
	a0 = a0 + (u32)-1;
	a2 = a1 + v1;
	a2 = s6 + a2;
	a0 = t2 - a0;
	vd_sb((a2 + (u32)0), a0, 283984U);
	a0 = 0U;
L_610:
	a2 = sp + 16U;
L_614:
	t5 = vd_lhu((a2 + (u32)0), 283996U);
	s1 = vf_lw((sp + 360U));
	t5 = s1 < t5;
	c = (t5 == 0); a0 = a0 + (u32)1; if (c) goto L_73c;
	a0 = a0 + (u32)-1;
	a2 = a1 + v1;
	a2 = s5 + a2;
	a0 = t2 - a0;
	vd_sb((a2 + (u32)0), a0, 284032U);
	a0 = 0U;
L_640:
	a2 = sp + 16U;
L_644:
	t5 = vd_lhu((a2 + (u32)0), 284044U);
	s1 = vf_lw((sp + 364U));
	t5 = s1 < t5;
	c = (t5 == 0); a0 = a0 + (u32)1; if (c) goto L_74c;
	a0 = a0 + (u32)-1;
	a2 = a1 + v1;
	a2 = s4 + a2;
	a0 = t2 - a0;
	vd_sb((a2 + (u32)0), a0, 284080U);
	a0 = 0U;
L_670:
	a2 = sp + 16U;
L_674:
	t5 = vd_lhu((a2 + (u32)0), 284092U);
	s1 = vf_lw((sp + 368U));
	t5 = s1 < t5;
	c = (t5 == 0); a0 = a0 + (u32)1; if (c) goto L_75c;
	a0 = a0 + (u32)-1;
	a2 = a1 + v1;
	a2 = s3 + a2;
	a0 = t2 - a0;
	vd_sb((a2 + (u32)0), a0, 284128U);
	a0 = 0U;
L_6a0:
	a2 = sp + 16U;
L_6a4:
	t5 = vd_lhu((a2 + (u32)0), 284140U);
	s1 = vf_lw((sp + 372U));
	t5 = s1 < t5;
	c = (t5 == 0); a0 = a0 + (u32)1; if (c) goto L_76c;
	a0 = a0 + (u32)-1;
	a2 = a1 + v1;
	a2 = s2 + a2;
	a0 = t2 - a0;
	vd_sb((a2 + (u32)0), a0, 284176U);
	a0 = 0U;
L_6d0:
	a2 = sp + 16U;
L_6d4:
	t5 = vd_lhu((a2 + (u32)0), 284188U);
	s1 = vf_lw((sp + 376U));
	t5 = s1 < t5;
	c = (t5 == 0); a0 = a0 + (u32)1; if (c) goto L_77c;
	a0 = a0 + (u32)-1;
	t5 = vf_lw((sp + 320U));
	a2 = a1 + v1;
	a0 = t2 - a0;
	a2 = t5 + a2;
	vd_sb((a2 + (u32)0), a0, 284228U);
	t7 = t7 + (u32)-2;
L_704:
	c = 1; v1 = v1 + (u32)1; if (c) goto L_4d0;
L_70c:
	c = (a0 != a3); a2 = a2 + (u32)2; if (c) goto L_584;
	c = 1; a0 = 0U; if (c) goto L_5b0;
L_71c:
	c = (a0 != a3); a2 = a2 + (u32)2; if (c) goto L_5b4;
	c = 1; a0 = 0U; if (c) goto L_5e0;
L_72c:
	c = (a0 != a3); a2 = a2 + (u32)2; if (c) goto L_5e4;
	c = 1; a0 = 0U; if (c) goto L_610;
L_73c:
	c = (a0 != a3); a2 = a2 + (u32)2; if (c) goto L_614;
	c = 1; a0 = 0U; if (c) goto L_640;
L_74c:
	c = (a0 != a3); a2 = a2 + (u32)2; if (c) goto L_644;
	c = 1; a0 = 0U; if (c) goto L_670;
L_75c:
	c = (a0 != a3); a2 = a2 + (u32)2; if (c) goto L_674;
	c = 1; a0 = 0U; if (c) goto L_6a0;
L_76c:
	c = (a0 != a3); a2 = a2 + (u32)2; if (c) goto L_6a4;
	c = 1; a0 = 0U; if (c) goto L_6d0;
L_77c:
	c = (a0 != a3); a2 = a2 + (u32)2; if (c) goto L_6d4;
	c = 1; t7 = t7 + (u32)-2; if (c) goto L_704;
L_78c:
	a0 = vf_lw((sp + 324U));
	a1 = a1 + (u32)1;
	a3 = a0 + v0;
	a0 = vd_lbu((v1 + (u32)0), 284384U);
	v1 = v1 + (u32)1;
	a0 = a0 >> 1;
	vd_sb((a3 + (u32)0), a0, 284396U);
	a0 = vf_lw((sp + 328U));
	t0 = vd_lbu((a2 + (u32)-1), 284404U);
	a3 = a0 + v0;
	a0 = vd_lbu((v1 + (u32)-1), 284412U);
	a0 = a0 + t0;
	a0 = (u32)((s32)a0 >> 2);
	vd_sb((a3 + (u32)0), a0, 284424U);
	a0 = vf_lw((sp + 332U));
	t0 = vd_lbu((a1 + (u32)-1), 284432U);
	a3 = a0 + v0;
	a0 = vd_lbu((v1 + (u32)-1), 284440U);
	a0 = a0 + t0;
	a0 = (u32)((s32)a0 >> 2);
	vd_sb((a3 + (u32)0), a0, 284452U);
	a0 = vf_lw((sp + 336U));
	a3 = a0 + v0;
	a0 = vd_lbu((a2 + (u32)-1), 284464U);
	a0 = a0 >> 1;
	vd_sb((a3 + (u32)0), a0, 284472U);
	a0 = vf_lw((sp + 340U));
	a3 = a0 + v0;
	a0 = vd_lbu((a1 + (u32)-1), 284484U);
	v0 = v0 + (u32)1;
	a0 = a0 >> 1;
	c = 1; vd_sb((a3 + (u32)0), a0, 284500U); if (c) goto L_3a4;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_write_reg_para1 (.text+0x459ec, 886 insns, frame 40) */
u64 noinline vae_tisp_defog_write_reg_para1(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[11] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	a0 = a0 << 2;
	a0 = a0 + v0;
	vf_sw((sp + 36U), ra);
	vf_sw((sp + 32U), s3);
	vf_sw((sp + 28U), s2);
	vf_sw((sp + 24U), s1);
	vf_sw((sp + 20U), s0);
	v0 = vd_lw((a0 + (u32)0), 285204U);
	s2 = 8191U << 16;
	s1 = 0;
	s0 = vd_lw((v0 + (u32)12), 285216U);
	s1 = s1 + ((u32)(uintptr_t)vae_x_system_reg_write + 0U);
	a0 = (u32)49184;
	v0 = vd_lhu((s0 + (u32)6), 285228U);
	a1 = vd_lhu((s0 + (u32)4), 285232U);
	s3 = 7936U << 16;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285252U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)10), 285260U);
	a1 = vd_lhu((s0 + (u32)8), 285264U);
	a0 = (u32)49188;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285284U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)14), 285292U);
	a1 = vd_lhu((s0 + (u32)12), 285296U);
	a0 = (u32)49192;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285316U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)18), 285324U);
	a1 = vd_lhu((s0 + (u32)16), 285328U);
	a0 = (u32)49196;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285348U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)22), 285356U);
	a1 = vd_lhu((s0 + (u32)20), 285360U);
	a0 = (u32)49200;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285380U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)26), 285388U);
	a1 = vd_lhu((s0 + (u32)24), 285392U);
	a0 = (u32)49204;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285412U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)30), 285420U);
	a1 = vd_lhu((s0 + (u32)28), 285424U);
	a0 = (u32)49208;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285444U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)34), 285452U);
	a1 = vd_lhu((s0 + (u32)32), 285456U);
	a0 = (u32)49212;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285476U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)38), 285484U);
	a1 = vd_lhu((s0 + (u32)36), 285488U);
	a0 = (u32)49216;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285508U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)42), 285516U);
	a1 = vd_lhu((s0 + (u32)40), 285520U);
	a0 = (u32)49220;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285540U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)46), 285548U);
	a1 = vd_lhu((s0 + (u32)44), 285552U);
	a0 = (u32)49224;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 8191U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285572U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lhu((s0 + (u32)50), 285580U);
	a0 = (u32)49228;
	a1 = a1 << 16;
	s2 = a1 & s2;
	a1 = vd_lhu((s0 + (u32)48), 285596U);
	a1 = a1 & 8191U;
	tg = s1; a1 = s2 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285604U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)54), 285612U);
	a1 = vd_lhu((s0 + (u32)52), 285616U);
	s2 = 16383U << 16;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	a1 = v0 | a1;
	tg = s1; a0 = (u32)49232; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285640U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)58), 285648U);
	a1 = vd_lhu((s0 + (u32)56), 285652U);
	a0 = (u32)49236;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285672U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)62), 285680U);
	a1 = vd_lhu((s0 + (u32)60), 285684U);
	a0 = (u32)49240;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285704U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)66), 285712U);
	a1 = vd_lhu((s0 + (u32)64), 285716U);
	a0 = (u32)49244;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285736U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)70), 285744U);
	a1 = vd_lhu((s0 + (u32)68), 285748U);
	a0 = (u32)49248;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285768U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)74), 285776U);
	a1 = vd_lhu((s0 + (u32)72), 285780U);
	a0 = (u32)49252;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285800U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)78), 285808U);
	a1 = vd_lhu((s0 + (u32)76), 285812U);
	a0 = (u32)49256;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285832U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)82), 285840U);
	a1 = vd_lhu((s0 + (u32)80), 285844U);
	a0 = (u32)49260;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285864U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)86), 285872U);
	a1 = vd_lhu((s0 + (u32)84), 285876U);
	a0 = (u32)49264;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285896U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)90), 285904U);
	a1 = vd_lhu((s0 + (u32)88), 285908U);
	a0 = (u32)49268;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285928U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)94), 285936U);
	a1 = vd_lhu((s0 + (u32)92), 285940U);
	a0 = (u32)49272;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285960U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)98), 285968U);
	a1 = vd_lhu((s0 + (u32)96), 285972U);
	a0 = (u32)49276;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285992U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)102), 286000U);
	a1 = vd_lhu((s0 + (u32)100), 286004U);
	a0 = (u32)49280;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286024U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lhu((s0 + (u32)106), 286032U);
	a1 = vd_lhu((s0 + (u32)104), 286036U);
	a0 = (u32)49284;
	v0 = v0 << 16;
	v0 = v0 & s2;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286056U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lhu((s0 + (u32)110), 286064U);
	a0 = (u32)49288;
	a1 = a1 << 16;
	s2 = a1 & s2;
	a1 = vd_lhu((s0 + (u32)108), 286080U);
	a1 = a1 & 16383U;
	tg = s1; a1 = s2 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286088U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lhu((s0 + (u32)112), 286096U);
	a0 = (u32)49292;
	s2 = 31U << 16;
	tg = s1; a1 = a1 & 16383U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286108U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)463), 286116U);
	a1 = vd_lbu((s0 + (u32)464), 286120U);
	a0 = (u32)49296;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)462), 286148U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)465), 286160U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286172U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)467), 286180U);
	a1 = vd_lbu((s0 + (u32)468), 286184U);
	a0 = (u32)49300;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)466), 286212U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)469), 286224U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286236U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)471), 286244U);
	a1 = vd_lbu((s0 + (u32)472), 286248U);
	a0 = (u32)49304;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)470), 286276U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)473), 286288U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286300U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)475), 286308U);
	a1 = vd_lbu((s0 + (u32)476), 286312U);
	a0 = (u32)49308;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)474), 286340U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)477), 286352U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286364U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)479), 286372U);
	a1 = vd_lbu((s0 + (u32)480), 286376U);
	a0 = (u32)49312;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)478), 286404U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)481), 286416U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286428U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)483), 286436U);
	a1 = vd_lbu((s0 + (u32)484), 286440U);
	a0 = (u32)49316;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)482), 286468U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)485), 286480U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286492U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)487), 286500U);
	a1 = vd_lbu((s0 + (u32)488), 286504U);
	a0 = (u32)49320;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)486), 286532U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)489), 286544U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286556U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)491), 286564U);
	a1 = vd_lbu((s0 + (u32)492), 286568U);
	a0 = (u32)49324;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)490), 286596U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)493), 286608U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286620U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)495), 286628U);
	a1 = vd_lbu((s0 + (u32)496), 286632U);
	a0 = (u32)49328;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)494), 286660U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)497), 286672U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286684U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)499), 286692U);
	a1 = vd_lbu((s0 + (u32)500), 286696U);
	a0 = (u32)49332;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)498), 286724U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)501), 286736U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286748U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)503), 286756U);
	a1 = vd_lbu((s0 + (u32)504), 286760U);
	a0 = (u32)49336;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)502), 286788U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)505), 286800U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286812U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)507), 286820U);
	a1 = vd_lbu((s0 + (u32)508), 286824U);
	a0 = (u32)49340;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)506), 286852U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)509), 286864U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286876U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)511), 286884U);
	a1 = vd_lbu((s0 + (u32)512), 286888U);
	a0 = (u32)49344;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)510), 286916U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)513), 286928U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 286940U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)515), 286948U);
	a1 = vd_lbu((s0 + (u32)516), 286952U);
	a0 = (u32)49348;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)514), 286980U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)517), 286992U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287004U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)519), 287012U);
	a1 = vd_lbu((s0 + (u32)520), 287016U);
	a0 = (u32)49352;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)518), 287044U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)521), 287056U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287068U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)523), 287076U);
	a1 = vd_lbu((s0 + (u32)524), 287080U);
	a0 = (u32)49356;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)522), 287108U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)525), 287120U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287132U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)527), 287140U);
	a1 = vd_lbu((s0 + (u32)528), 287144U);
	a0 = (u32)49360;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)526), 287172U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)529), 287184U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287196U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)531), 287204U);
	a1 = vd_lbu((s0 + (u32)532), 287208U);
	a0 = (u32)49364;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)530), 287236U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)533), 287248U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287260U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)535), 287268U);
	a1 = vd_lbu((s0 + (u32)536), 287272U);
	a0 = (u32)49368;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)534), 287300U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)537), 287312U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287324U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)539), 287332U);
	a1 = vd_lbu((s0 + (u32)540), 287336U);
	a0 = (u32)49372;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)538), 287364U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)541), 287376U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287388U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)543), 287396U);
	a1 = vd_lbu((s0 + (u32)544), 287400U);
	a0 = (u32)49376;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)542), 287428U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)545), 287440U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287452U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)547), 287460U);
	a1 = vd_lbu((s0 + (u32)548), 287464U);
	a0 = (u32)49380;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)546), 287492U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)549), 287504U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287516U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)551), 287524U);
	a1 = vd_lbu((s0 + (u32)552), 287528U);
	a0 = (u32)49384;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)550), 287556U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)553), 287568U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287580U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)555), 287588U);
	a1 = vd_lbu((s0 + (u32)556), 287592U);
	a0 = (u32)49388;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)554), 287620U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)557), 287632U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287644U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)559), 287652U);
	a1 = vd_lbu((s0 + (u32)560), 287656U);
	a0 = (u32)49392;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)558), 287684U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)561), 287696U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287708U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)563), 287716U);
	a1 = vd_lbu((s0 + (u32)564), 287720U);
	a0 = (u32)49396;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)562), 287748U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)565), 287760U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287772U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)567), 287780U);
	a1 = vd_lbu((s0 + (u32)568), 287784U);
	a0 = (u32)49400;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)566), 287812U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)569), 287824U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287836U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)571), 287844U);
	a1 = vd_lbu((s0 + (u32)572), 287848U);
	a0 = (u32)49404;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)570), 287876U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)573), 287888U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287900U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)575), 287908U);
	a1 = vd_lbu((s0 + (u32)576), 287912U);
	a0 = (u32)49408;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)574), 287940U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)577), 287952U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 287964U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)579), 287972U);
	a1 = vd_lbu((s0 + (u32)580), 287976U);
	a0 = (u32)49412;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)578), 288004U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)581), 288016U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288028U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)583), 288036U);
	a1 = vd_lbu((s0 + (u32)584), 288040U);
	a0 = (u32)49416;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)582), 288068U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)585), 288080U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288092U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)587), 288100U);
	a1 = vd_lbu((s0 + (u32)588), 288104U);
	a0 = (u32)49420;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)586), 288132U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)589), 288144U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288156U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)591), 288164U);
	a1 = vd_lbu((s0 + (u32)592), 288168U);
	a0 = (u32)49424;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)590), 288196U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)593), 288208U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288220U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)595), 288228U);
	a1 = vd_lbu((s0 + (u32)596), 288232U);
	a0 = (u32)49428;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)594), 288260U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)597), 288272U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288284U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)599), 288292U);
	a1 = vd_lbu((s0 + (u32)600), 288296U);
	a0 = (u32)49432;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)598), 288324U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)601), 288336U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288348U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)603), 288356U);
	a1 = vd_lbu((s0 + (u32)604), 288360U);
	a0 = (u32)49436;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)602), 288388U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)605), 288400U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288412U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)607), 288420U);
	a1 = vd_lbu((s0 + (u32)608), 288424U);
	a0 = (u32)49440;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)606), 288452U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)609), 288464U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288476U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)611), 288484U);
	a1 = vd_lbu((s0 + (u32)612), 288488U);
	a0 = (u32)49444;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)610), 288516U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)613), 288528U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288540U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)615), 288548U);
	a1 = vd_lbu((s0 + (u32)616), 288552U);
	a0 = (u32)49448;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s2;
	v0 = v0 & 7936U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)614), 288580U);
	a1 = a1 & 31U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)617), 288592U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288604U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)619), 288612U);
	v0 = vd_lbu((s0 + (u32)620), 288616U);
	ra = vf_lw((sp + 36U));
	a1 = a1 << 8;
	v0 = v0 << 16;
	a1 = a1 & 7936U;
	s2 = v0 & s2;
	s2 = a1 | s2;
	a1 = vd_lbu((s0 + (u32)618), 288644U);
	v0 = 7936U << 16;
	s3 = vf_lw((sp + 32U));
	a1 = a1 & 31U;
	s2 = s2 | a1;
	a1 = vd_lbu((s0 + (u32)621), 288664U);
	t9 = s1;
	s0 = vf_lw((sp + 20U));
	a1 = a1 << 24;
	a1 = a1 & v0;
	s1 = vf_lw((sp + 24U));
	a1 = s2 | a1;
	s2 = vf_lw((sp + 28U));
	a0 = (u32)49452;
	tg = t9;  return vae_call(tg, a0, a1, a2, a3, csp, 288700U);
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_write_reg_para2 (.text+0x467c4, 1073 insns, frame 48) */
u64 noinline vae_tisp_defog_write_reg_para2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[13] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	a0 = a0 << 2;
	a0 = a0 + v0;
	vf_sw((sp + 44U), ra);
	vf_sw((sp + 40U), s6);
	vf_sw((sp + 32U), s4);
	vf_sw((sp + 28U), s3);
	vf_sw((sp + 24U), s2);
	vf_sw((sp + 20U), s1);
	vf_sw((sp + 36U), s5);
	vf_sw((sp + 16U), s0);
	v0 = vd_lw((a0 + (u32)0), 288760U);
	s4 = 63U << 16;
	v1 = 256U << 16;
	s0 = vd_lw((v0 + (u32)20), 288772U);
	s5 = vd_lw((v0 + (u32)12), 288776U);
	s1 = 0;
	v0 = vd_lbu((s0 + (u32)82), 288784U);
	a1 = vd_lbu((s0 + (u32)81), 288788U);
	s1 = s1 + ((u32)(uintptr_t)vae_x_system_reg_write + 0U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)83), 288816U);
	a0 = (u32)49168;
	s3 = 127U << 16;
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)80), 288836U);
	s2 = 32512U << 16;
	s6 = 16383U << 16;
	a1 = a1 << 24;
	a1 = a1 & v1;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288856U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)68), 288864U);
	a0 = (u32)49456;
	v0 = vd_lbu((v1 + (u32)1), 288872U);
	a1 = vd_lbu((v1 + (u32)2), 288876U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)0), 288900U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)3), 288912U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288924U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)68), 288932U);
	a0 = (u32)49460;
	v0 = vd_lbu((v1 + (u32)5), 288940U);
	a1 = vd_lbu((v1 + (u32)6), 288944U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)4), 288968U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)7), 288980U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 288992U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)68), 289000U);
	a0 = (u32)49464;
	v0 = vd_lbu((v1 + (u32)9), 289008U);
	a1 = vd_lbu((v1 + (u32)10), 289012U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)8), 289036U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)11), 289048U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289060U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)68), 289068U);
	a0 = (u32)49468;
	v0 = vd_lbu((v1 + (u32)13), 289076U);
	a1 = vd_lbu((v1 + (u32)14), 289080U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)12), 289104U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)15), 289116U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289128U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)68), 289136U);
	a0 = (u32)49472;
	v0 = vd_lbu((v1 + (u32)17), 289144U);
	a1 = vd_lbu((v1 + (u32)18), 289148U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)16), 289172U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)19), 289184U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289196U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)68), 289204U);
	a0 = (u32)49476;
	v0 = vd_lbu((v1 + (u32)21), 289212U);
	a1 = vd_lbu((v1 + (u32)22), 289216U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)20), 289240U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)23), 289252U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289264U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)68), 289272U);
	a0 = (u32)49480;
	v0 = vd_lbu((v1 + (u32)25), 289280U);
	a1 = vd_lbu((v1 + (u32)26), 289284U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)24), 289308U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)27), 289320U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289332U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)68), 289340U);
	a0 = (u32)49484;
	v0 = vd_lbu((v1 + (u32)29), 289348U);
	a1 = vd_lbu((v1 + (u32)30), 289352U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)28), 289376U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)31), 289388U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289400U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)72), 289408U);
	a0 = (u32)49488;
	v0 = vd_lbu((v1 + (u32)1), 289416U);
	a1 = vd_lbu((v1 + (u32)2), 289420U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)0), 289444U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)3), 289456U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289468U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)72), 289476U);
	a0 = (u32)49492;
	v0 = vd_lbu((v1 + (u32)5), 289484U);
	a1 = vd_lbu((v1 + (u32)6), 289488U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)4), 289512U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)7), 289524U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289536U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)72), 289544U);
	a0 = (u32)49496;
	v0 = vd_lbu((v1 + (u32)9), 289552U);
	a1 = vd_lbu((v1 + (u32)10), 289556U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)8), 289580U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)11), 289592U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289604U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)72), 289612U);
	a0 = (u32)49500;
	v0 = vd_lbu((v1 + (u32)13), 289620U);
	a1 = vd_lbu((v1 + (u32)14), 289624U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)12), 289648U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)15), 289660U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289672U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)72), 289680U);
	a0 = (u32)49504;
	v0 = vd_lbu((v1 + (u32)17), 289688U);
	a1 = vd_lbu((v1 + (u32)18), 289692U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)16), 289716U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)19), 289728U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289740U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)72), 289748U);
	a0 = (u32)49508;
	v0 = vd_lbu((v1 + (u32)21), 289756U);
	a1 = vd_lbu((v1 + (u32)22), 289760U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)20), 289784U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)23), 289796U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289808U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)72), 289816U);
	a0 = (u32)49512;
	v0 = vd_lbu((v1 + (u32)25), 289824U);
	a1 = vd_lbu((v1 + (u32)26), 289828U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)24), 289852U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)27), 289864U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289876U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)72), 289884U);
	a0 = (u32)49516;
	v0 = vd_lbu((v1 + (u32)29), 289892U);
	a1 = vd_lbu((v1 + (u32)30), 289896U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)28), 289920U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)31), 289932U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289944U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + (u32)4), 289952U);
	a1 = vd_lw((s0 + (u32)0), 289956U);
	a0 = (u32)49520;
	v0 = v0 << 16;
	v0 = v0 & s6;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 289976U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + (u32)12), 289984U);
	a1 = vd_lw((s0 + (u32)8), 289988U);
	a0 = (u32)49524;
	v0 = v0 << 16;
	v0 = v0 & s6;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290008U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + (u32)20), 290016U);
	a1 = vd_lw((s0 + (u32)16), 290020U);
	a0 = (u32)49528;
	v0 = v0 << 16;
	v0 = v0 & s6;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290040U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + (u32)28), 290048U);
	a1 = vd_lw((s0 + (u32)24), 290052U);
	a0 = (u32)49532;
	v0 = v0 << 16;
	v0 = v0 & s6;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290072U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + (u32)36), 290080U);
	a1 = vd_lw((s0 + (u32)32), 290084U);
	a0 = (u32)49536;
	v0 = v0 << 16;
	v0 = v0 & s6;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290104U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + (u32)44), 290112U);
	a1 = vd_lw((s0 + (u32)40), 290116U);
	a0 = (u32)49540;
	v0 = v0 << 16;
	v0 = v0 & s6;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290136U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + (u32)52), 290144U);
	a1 = vd_lw((s0 + (u32)48), 290148U);
	a0 = (u32)49544;
	v0 = v0 << 16;
	v0 = v0 & s6;
	a1 = a1 & 16383U;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290168U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lw((s0 + (u32)60), 290176U);
	a0 = (u32)49548;
	a1 = a1 << 16;
	s6 = a1 & s6;
	a1 = vd_lw((s0 + (u32)56), 290192U);
	a1 = a1 & 16383U;
	tg = s1; a1 = s6 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290200U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lw((s0 + (u32)64), 290208U);
	a0 = (u32)49552;
	s6 = 63U << 16;
	tg = s1; a1 = a1 & 16383U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290220U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)76), 290228U);
	a0 = (u32)49556;
	v0 = vd_lbu((v1 + (u32)1), 290236U);
	a1 = vd_lbu((v1 + (u32)2), 290240U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)0), 290264U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)3), 290276U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290288U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)76), 290296U);
	a0 = (u32)49560;
	v0 = vd_lbu((v1 + (u32)5), 290304U);
	a1 = vd_lbu((v1 + (u32)6), 290308U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)4), 290332U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)7), 290344U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290356U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)76), 290364U);
	a0 = (u32)49564;
	v0 = vd_lbu((v1 + (u32)9), 290372U);
	a1 = vd_lbu((v1 + (u32)10), 290376U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)8), 290400U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)11), 290412U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290424U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)76), 290432U);
	a0 = (u32)49568;
	v0 = vd_lbu((v1 + (u32)13), 290440U);
	a1 = vd_lbu((v1 + (u32)14), 290444U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)12), 290468U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)15), 290480U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290492U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)76), 290500U);
	a0 = (u32)49572;
	v0 = vd_lbu((v1 + (u32)17), 290508U);
	a1 = vd_lbu((v1 + (u32)18), 290512U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)16), 290536U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)19), 290548U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290560U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)76), 290568U);
	a0 = (u32)49576;
	v0 = vd_lbu((v1 + (u32)21), 290576U);
	a1 = vd_lbu((v1 + (u32)22), 290580U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)20), 290604U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)23), 290616U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290628U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)76), 290636U);
	a0 = (u32)49580;
	v0 = vd_lbu((v1 + (u32)25), 290644U);
	a1 = vd_lbu((v1 + (u32)26), 290648U);
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)24), 290672U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((v1 + (u32)27), 290684U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290696U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + (u32)76), 290704U);
	a0 = (u32)49584;
	a1 = vd_lbu((v1 + (u32)29), 290712U);
	v0 = vd_lbu((v1 + (u32)30), 290716U);
	a1 = a1 << 8;
	v0 = v0 << 16;
	a1 = a1 & 32512U;
	s3 = v0 & s3;
	s3 = a1 | s3;
	a1 = vd_lbu((v1 + (u32)28), 290740U);
	a1 = a1 & 127U;
	s3 = s3 | a1;
	a1 = vd_lbu((v1 + (u32)31), 290752U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = s3 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290764U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)117), 290772U);
	a1 = vd_lbu((s0 + (u32)118), 290776U);
	s2 = 16128U << 16;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)116), 290804U);
	a0 = (u32)49588;
	s3 = 16128U << 16;
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)119), 290824U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290836U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)121), 290844U);
	a1 = vd_lbu((s0 + (u32)122), 290848U);
	a0 = (u32)49592;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)120), 290876U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)123), 290888U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290900U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)125), 290908U);
	a1 = vd_lbu((s0 + (u32)126), 290912U);
	a0 = (u32)49596;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)124), 290940U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)127), 290952U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 290964U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)129), 290972U);
	a1 = vd_lbu((s0 + (u32)130), 290976U);
	a0 = (u32)49600;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)128), 291004U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)131), 291016U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291028U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)132), 291036U);
	a0 = (u32)49604;
	tg = s1; a1 = a1 & 63U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291044U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)134), 291052U);
	a1 = vd_lbu((s0 + (u32)135), 291056U);
	a0 = (u32)49608;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)133), 291084U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)136), 291096U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291108U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)138), 291116U);
	a1 = vd_lbu((s0 + (u32)139), 291120U);
	a0 = (u32)49612;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)137), 291148U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)140), 291160U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291172U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)142), 291180U);
	a1 = vd_lbu((s0 + (u32)143), 291184U);
	a0 = (u32)49616;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)141), 291212U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)144), 291224U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291236U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)146), 291244U);
	a1 = vd_lbu((s0 + (u32)147), 291248U);
	a0 = (u32)49620;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)145), 291276U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)148), 291288U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291300U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)149), 291308U);
	a0 = (u32)49624;
	tg = s1; a1 = a1 & 63U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291316U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)151), 291324U);
	a1 = vd_lbu((s0 + (u32)152), 291328U);
	a0 = (u32)49628;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)150), 291356U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)153), 291368U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291380U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)155), 291388U);
	a1 = vd_lbu((s0 + (u32)156), 291392U);
	a0 = (u32)49632;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)154), 291420U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)157), 291432U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291444U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)159), 291452U);
	a1 = vd_lbu((s0 + (u32)160), 291456U);
	a0 = (u32)49636;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)158), 291484U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)161), 291496U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291508U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)163), 291516U);
	a1 = vd_lbu((s0 + (u32)164), 291520U);
	a0 = (u32)49640;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)162), 291548U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)165), 291560U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291572U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)166), 291580U);
	a0 = (u32)49644;
	tg = s1; a1 = a1 & 63U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291588U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)168), 291596U);
	a1 = vd_lbu((s0 + (u32)169), 291600U);
	a0 = (u32)49648;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)167), 291628U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)170), 291640U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291652U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)172), 291660U);
	a1 = vd_lbu((s0 + (u32)173), 291664U);
	a0 = (u32)49652;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)171), 291692U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)174), 291704U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291716U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)176), 291724U);
	a1 = vd_lbu((s0 + (u32)177), 291728U);
	a0 = (u32)49656;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)175), 291756U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)178), 291768U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291780U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)180), 291788U);
	a1 = vd_lbu((s0 + (u32)181), 291792U);
	a0 = (u32)49660;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)179), 291820U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)182), 291832U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291844U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)183), 291852U);
	a0 = (u32)49664;
	tg = s1; a1 = a1 & 63U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291860U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)185), 291868U);
	a1 = vd_lbu((s0 + (u32)186), 291872U);
	a0 = (u32)49668;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)184), 291900U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)187), 291912U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291924U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)189), 291932U);
	a1 = vd_lbu((s0 + (u32)190), 291936U);
	a0 = (u32)49672;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)188), 291964U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)191), 291976U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 291988U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)193), 291996U);
	a1 = vd_lbu((s0 + (u32)194), 292000U);
	a0 = (u32)49676;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)192), 292028U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)195), 292040U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292052U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)197), 292060U);
	a1 = vd_lbu((s0 + (u32)198), 292064U);
	a0 = (u32)49680;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)196), 292092U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)199), 292104U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292116U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)200), 292124U);
	a0 = (u32)49684;
	tg = s1; a1 = a1 & 63U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292132U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)202), 292140U);
	a1 = vd_lbu((s0 + (u32)203), 292144U);
	a0 = (u32)49688;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s4;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)201), 292172U);
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)204), 292184U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292196U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)206), 292204U);
	v0 = vd_lbu((s0 + (u32)207), 292208U);
	a0 = (u32)49692;
	a1 = a1 << 8;
	v0 = v0 << 16;
	a1 = a1 & 16128U;
	s4 = v0 & s4;
	s4 = a1 | s4;
	a1 = vd_lbu((s0 + (u32)205), 292236U);
	a1 = a1 & 63U;
	s4 = s4 | a1;
	a1 = vd_lbu((s0 + (u32)208), 292248U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = s4 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292260U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)210), 292268U);
	a1 = vd_lbu((s0 + (u32)211), 292272U);
	a0 = (u32)49696;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s6;
	v0 = v0 & 16128U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)209), 292300U);
	s2 = 32512U << 16;
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)212), 292316U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292328U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)215), 292336U);
	v0 = vd_lbu((s0 + (u32)214), 292340U);
	a0 = (u32)49700;
	a1 = a1 << 16;
	s6 = a1 & s6;
	a1 = vd_lbu((s0 + (u32)213), 292356U);
	v0 = v0 << 8;
	v0 = v0 & 16128U;
	v0 = v0 | s6;
	a1 = a1 & 63U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)216), 292380U);
	a1 = a1 << 24;
	a1 = a1 & s3;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292392U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)217), 292400U);
	a0 = (u32)49704;
	s3 = 127U << 16;
	tg = s1; a1 = a1 & 63U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292412U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)85), 292420U);
	a1 = vd_lbu((s0 + (u32)86), 292424U);
	a0 = (u32)49708;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)84), 292452U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)87), 292464U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292476U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)89), 292484U);
	a1 = vd_lbu((s0 + (u32)90), 292488U);
	a0 = (u32)49712;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)88), 292516U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)91), 292528U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292540U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)93), 292548U);
	a1 = vd_lbu((s0 + (u32)94), 292552U);
	a0 = (u32)49716;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)92), 292580U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)95), 292592U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292604U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)97), 292612U);
	a1 = vd_lbu((s0 + (u32)98), 292616U);
	a0 = (u32)49720;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)96), 292644U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)99), 292656U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292668U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)101), 292676U);
	a1 = vd_lbu((s0 + (u32)102), 292680U);
	a0 = (u32)49724;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)100), 292708U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)103), 292720U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292732U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)105), 292740U);
	a1 = vd_lbu((s0 + (u32)106), 292744U);
	a0 = (u32)49728;
	v0 = v0 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v0 = v0 & 32512U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)104), 292772U);
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)107), 292784U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292796U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lbu((s0 + (u32)109), 292804U);
	a1 = vd_lbu((s0 + (u32)110), 292808U);
	a0 = (u32)49732;
	v1 = v1 << 8;
	a1 = a1 << 16;
	a1 = a1 & s3;
	v1 = v1 & 32512U;
	v1 = v1 | a1;
	a1 = vd_lbu((s0 + (u32)108), 292836U);
	a1 = a1 & 127U;
	v1 = v1 | a1;
	a1 = vd_lbu((s0 + (u32)111), 292848U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v1 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292860U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s0 + (u32)114), 292868U);
	v0 = vd_lbu((s0 + (u32)113), 292872U);
	a0 = (u32)49736;
	a1 = a1 << 16;
	s3 = a1 & s3;
	a1 = vd_lbu((s0 + (u32)112), 292888U);
	v0 = v0 << 8;
	v0 = v0 & 32512U;
	v0 = v0 | s3;
	a1 = a1 & 127U;
	v0 = v0 | a1;
	a1 = vd_lbu((s0 + (u32)115), 292912U);
	a1 = a1 << 24;
	a1 = a1 & s2;
	tg = s1; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292924U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vd_lbu((s5 + (u32)623), 292932U);
	a0 = (u32)49824;
	tg = s1; a1 = a1 & 31U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 292940U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	ra = vf_lw((sp + 44U));
	s6 = vf_lw((sp + 40U));
	s5 = vf_lw((sp + 36U));
	s4 = vf_lw((sp + 32U));
	s3 = vf_lw((sp + 28U));
	s2 = vf_lw((sp + 24U));
	s0 = vf_lw((sp + 16U));
	t9 = s1;
	s1 = vf_lw((sp + 20U));
	a1 = (u32)15;
	a0 = (u32)49156;
	tg = t9;  return vae_call(tg, a0, a1, a2, a3, csp, 292992U);
	return ((u64)v1 << 32) | v0;
}

/* OEM Tiziano_defog_soft (.text+0x47d3c, 755 insns, frame 264) */
u64 noinline vae_Tiziano_defog_soft(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[67] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = a1 + (u32)2184;
	vf_sw((sp + 256U), s8);
	vf_sw((sp + 252U), s7);
	vf_sw((sp + 248U), s6);
	vf_sw((sp + 224U), s0);
	vf_sw((sp + 260U), ra);
	vf_sw((sp + 244U), s5);
	vf_sw((sp + 240U), s4);
	vf_sw((sp + 236U), s3);
	vf_sw((sp + 232U), s2);
	vf_sw((sp + 228U), s1);
	vf_sw((sp + 132U), v0);
	v0 = vd_lbu((a1 + (u32)2455), 294256U);
	s4 = vd_lw((a1 + (u32)2180), 294260U);
	s5 = vd_lw((a1 + (u32)2176), 294264U);
	vf_sw((sp + 136U), v0);
	v0 = vd_lbu((a1 + (u32)2456), 294272U);
	v1 = vd_lbu((a1 + (u32)2457), 294276U);
	a3 = vd_lbu((a1 + (u32)2417), 294280U);
	vf_sw((sp + 140U), v0);
	v0 = a1 + (u32)2638;
	vf_sw((sp + 72U), v0);
	v0 = a1 + (u32)2818;
	vf_sw((sp + 76U), v0);
	v0 = a1 + (u32)3690;
	vf_sw((sp + 144U), v0);
	v0 = vd_lbu((a1 + (u32)2415), 294312U);
	s0 = a1;
	t0 = a1 + (u32)2998;
	vf_sw((sp + 148U), v0);
	v0 = vd_lbu((a1 + (u32)2416), 294328U);
	s6 = a1 + (u32)2458;
	t5 = a1 + (u32)2364;
	vf_sw((sp + 80U), v0);
	v0 = vd_lbu((a1 + (u32)2419), 294344U);
	t6 = a1 + (u32)3178;
	t7 = a1 + (u32)3434;
	vf_sw((sp + 44U), v0);
	v0 = vd_lbu((a1 + (u32)2420), 294360U);
	a0 = a0 << 2;
	t2 = 0U;
	vf_sw((sp + 152U), v0);
	v0 = vd_lbu((a1 + (u32)2421), 294376U);
	s8 = t0;
	vf_sw((sp + 104U), v0);
	v0 = vd_lbu((a1 + (u32)2422), 294388U);
	t1 = vd_lbu((a1 + (u32)2418), 294392U);
	vf_sw((sp + 108U), v0);
	v0 = vd_lbu((a1 + (u32)2423), 294400U);
	t1 = t1 - a3;
	a3 = a3 << 16;
	vf_sw((sp + 112U), v0);
	v0 = vd_lbu((a1 + (u32)2424), 294416U);
	a1 = vd_lbu((s5 + (u32)0), 294420U);
	vf_sw((sp + 156U), v0);
	v0 = (u32)31;
	v0 = v0 - v1;
	vf_sw((sp + 48U), v0);
	v0 = vd_lbu((s5 + (u32)1), 294440U);
	a1 = v0 - a1;
	vf_sw((sp + 84U), a1);
	a1 = vd_lbu((s5 + (u32)2), 294452U);
	v0 = a1 - v0;
	vf_sw((sp + 88U), v0);
	v0 = vd_lbu((s5 + (u32)3), 294464U);
	a1 = v0 - a1;
	vf_sw((sp + 92U), a1);
	a1 = vd_lbu((s5 + (u32)4), 294476U);
	v0 = a1 - v0;
	vf_sw((sp + 96U), v0);
	a1 = vd_lbu((s4 + (u32)0), 294488U);
	v0 = vd_lbu((s4 + (u32)1), 294492U);
	a1 = v0 - a1;
	vf_sw((sp + 160U), a1);
	a1 = vd_lbu((s4 + (u32)2), 294504U);
	v0 = a1 - v0;
	vf_sw((sp + 164U), v0);
	v0 = vd_lbu((s4 + (u32)3), 294516U);
	a1 = v0 - a1;
	vf_sw((sp + 168U), a1);
	a1 = vd_lbu((s4 + (u32)4), 294528U);
	v0 = a1 - v0;
	vf_sw((sp + 172U), v0);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	a0 = a0 + v0;
	v0 = vd_lw((a0 + (u32)0), 294552U);
	a0 = vf_lw((sp + 96U));
	s7 = vd_lw((v0 + (u32)56), 294560U);
	a0 = (u32)((s32)a0 >> 1);
	vf_sw((sp + 128U), a0);
	a0 = vf_lw((sp + 92U));
	a0 = (u32)((s32)a0 >> 1);
	vf_sw((sp + 124U), a0);
	a0 = vf_lw((sp + 88U));
	v0 = vd_lw((v0 + (u32)52), 294588U);
	vf_sw((sp + 40U), s6);
	a0 = (u32)((s32)a0 >> 1);
	vf_sw((sp + 120U), a0);
	a0 = vf_lw((sp + 84U));
	vf_sw((sp + 68U), v0);
	vf_sw((sp + 56U), v0);
	a0 = (u32)((s32)a0 >> 1);
	vf_sw((sp + 116U), a0);
	v0 = (u32)30;
	a0 = s0 + (u32)2638;
	v0 = v0 - v1;
	vf_sw((sp + 20U), a0);
	a0 = s0 + (u32)2818;
	vf_sw((sp + 180U), v0);
	vf_sw((sp + 16U), a0);
	v0 = 0;
	a0 = s0 + (u32)720;
	v0 = v0 + ((u32)(uintptr_t)vae_x___ashrdi3 + 0U);
	vf_sw((sp + 36U), a0);
	a0 = s0 + (u32)1440;
	vf_sw((sp + 28U), s0);
	vf_sw((sp + 52U), 0U);
	vf_sw((sp + 64U), v0);
	vf_sw((sp + 32U), a0);
L_1e4:
	v0 = vf_lw((sp + 132U));
	v1 = vf_lw((sp + 52U));
	s3 = 0U;
	t4 = v0 + t2;
	v0 = vf_lw((sp + 136U));
	v0 = (s32)v1 < (s32)v0;
	vf_sw((sp + 176U), v0);
	v0 = t0 + t2;
	vf_sw((sp + 100U), v0);
L_208:
	v0 = vf_lw((sp + 140U));
	v1 = vf_lw((sp + 176U));
	c = (v1 == 0); v0 = (s32)s3 < (s32)v0; if (c) goto L_474;
	c = (v0 == 0);  if (c) goto L_46c;
	t8 = vd_lw((s0 + (u32)2160), 294748U);
L_224:
	v0 = (u32)((s32)t8 >> 31);
	vf_sw((sp + 60U), v0);
	v0 = vf_lw((sp + 180U));
	t9 = s3 << 2;
	v1 = vf_lw((sp + 60U));
	v0 = (u32)((s32)t8 >> (v0 & 31));
	v0 = v0 & 1U;
	vf_sw((sp + 24U), v0);
	v0 = vf_lw((sp + 28U));
	vf_sw((sp + 220U), t0);
	vf_sw((sp + 216U), t4);
	v0 = v0 + t9;
	v0 = vd_lw((v0 + (u32)0), 294800U);
	vf_sw((sp + 212U), t2);
	vf_sw((sp + 208U), t1);
	acc = (u64)v0 * (u64)t8;
	vf_sw((sp + 204U), t7);
	vf_sw((sp + 200U), t6);
	vf_sw((sp + 196U), t5);
	vf_sw((sp + 192U), a3);
	vf_sw((sp + 188U), t9);
	vf_sw((sp + 184U), t8);
	a0 = (u32)acc;
	a1 = (u32)(acc >> 32);
	a2 = (u32)((s32)v1 * (s32)v0);
	v0 = vf_lw((sp + 64U));
	a1 = a2 + a1;
	tg = v0; a2 = vf_lw((sp + 48U)); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 294860U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vf_lw((sp + 24U));
	t9 = vf_lw((sp + 188U));
	t8 = vf_lw((sp + 184U));
	v0 = v1 + v0;
	s2 = (s32)v0 < (s32)256;
	v1 = (u32)255;
	if (s2 != 0) v1 = v0;
	v0 = vf_lw((sp + 36U));
	s2 = v1;
	v1 = vf_lw((sp + 60U));
	v0 = v0 + t9;
	v0 = vd_lw((v0 + (u32)0), 294912U);
	acc = (u64)v0 * (u64)t8;
	a0 = (u32)acc;
	a1 = (u32)(acc >> 32);
	a2 = (u32)((s32)v1 * (s32)v0);
	v0 = vf_lw((sp + 64U));
	a1 = a2 + a1;
	tg = v0; a2 = vf_lw((sp + 48U)); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 294940U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vf_lw((sp + 24U));
	t9 = vf_lw((sp + 188U));
	t8 = vf_lw((sp + 184U));
	v0 = v1 + v0;
	s1 = (s32)v0 < (s32)256;
	v1 = (u32)255;
	if (s1 != 0) v1 = v0;
	v0 = vf_lw((sp + 32U));
	s1 = v1;
	v1 = vf_lw((sp + 60U));
	t9 = v0 + t9;
	v0 = vd_lw((t9 + (u32)0), 294992U);
	acc = (u64)v0 * (u64)t8;
	a0 = (u32)acc;
	a1 = (u32)(acc >> 32);
	a2 = (u32)((s32)v1 * (s32)v0);
	v0 = vf_lw((sp + 64U));
	a1 = a2 + a1;
	tg = v0; a2 = vf_lw((sp + 48U)); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 295020U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vf_lw((sp + 24U));
	a1 = (u32)255;
	t4 = vf_lw((sp + 216U));
	v0 = v1 + v0;
	v1 = (s32)v0 < (s32)256;
	if (v1 == 0) v0 = a1;
	v1 = (u32)38;
	acc = (u64)((s64)(s32)s1 * (s64)(s32)v1);
	v1 = (u32)19;
	a0 = v0 << 3;
	a0 = a0 - v0;
	acc += (u64)((s64)(s32)s2 * (s64)(s32)v1);
	v1 = (u32)acc;
	v1 = v1 + a0;
	v1 = (u32)((s32)v1 >> 6);
	a0 = (s32)v1 < (s32)256;
	if (a0 == 0) v1 = a1;
	a1 = vf_lw((sp + 56U));
	a0 = s3 << 1;
	a0 = a1 + a0;
	a1 = vd_lbu((t4 + (u32)0), 295108U);
	a1 = v1 - a1;
	vd_sh((a0 + (u32)0), a1, 295116U);
	a0 = vf_lw((sp + 40U));
	vd_sb((t4 + (u32)0), v1, 295124U);
	t8 = a0 + s3;
	a0 = vf_lw((sp + 20U));
	a3 = vf_lw((sp + 192U));
	t5 = vf_lw((sp + 196U));
	a2 = a0 + s3;
	a0 = vf_lw((sp + 148U));
	t6 = vf_lw((sp + 200U));
	t7 = vf_lw((sp + 204U));
	t1 = vf_lw((sp + 208U));
	t2 = vf_lw((sp + 212U));
	c = (a0 != 0); t0 = vf_lw((sp + 220U)); if (c) goto L_8d0;
	a0 = vf_lw((sp + 16U));
	t9 = a0 + s3;
	a0 = vf_lw((sp + 80U));
	c = (a0 != 0); a1 = t6 + v1; if (c) goto L_59c;
	a0 = t6 + s2;
	vf_sw((sp + 24U), a0);
	a0 = t7 + s2;
	vf_sw((sp + 60U), a0);
	a0 = t6 + s2;
	a0 = vd_lbu((a0 + (u32)0), 295216U);
	a0 = a0 & 1U;
	c = (a0 == 0); a0 = (u32)((s32)s2 >> 4); if (c) goto L_48c;
	a0 = vf_lw((sp + 60U));
	a0 = vd_lbu((a0 + (u32)0), 295236U);
	vd_sb((t8 + (u32)0), a0, 295240U);
L_410:
	s2 = t6 + s1;
	a0 = vd_lbu((s2 + (u32)0), 295248U);
	a0 = a0 & 1U;
	c = (a0 == 0); t3 = t7 + s1; if (c) goto L_4ec;
	a0 = vd_lbu((t3 + (u32)0), 295264U);
	vd_sb((a2 + (u32)0), a0, 295268U);
L_42c:
	a0 = t6 + v0;
	a2 = vd_lbu((a0 + (u32)0), 295276U);
	a2 = a2 & 1U;
	c = (a2 == 0); s1 = t7 + v0; if (c) goto L_544;
	v0 = vd_lbu((s1 + (u32)0), 295292U);
	vd_sb((t9 + (u32)0), v0, 295296U);
L_448:
	v0 = vf_lw((sp + 144U));
	a0 = v0 + v1;
	v0 = vd_lbu((a1 + (u32)0), 295308U);
	v0 = v0 & 16U;
	c = (v0 == 0); v0 = s8 + s3; if (c) goto L_620;
	v1 = vd_lbu((a0 + (u32)0), 295324U);
L_464:
	c = 1; vd_sb((v0 + (u32)0), v1, 295332U); if (c) goto L_694;
L_46c:
	c = 1; t8 = vd_lw((s0 + (u32)2164), 295340U); if (c) goto L_224;
L_474:
	c = (v0 == 0);  if (c) goto L_484;
	c = 1; t8 = vd_lw((s0 + (u32)2168), 295356U); if (c) goto L_224;
L_484:
	c = 1; t8 = vd_lw((s0 + (u32)2172), 295364U); if (c) goto L_224;
L_48c:
	a0 = t5 + a0;
	t3 = vd_lbu((a0 + (u32)0), 295372U);
	a0 = vd_lbu((a0 + (u32)1), 295376U);
	s2 = s2 & 15U;
	a0 = a0 - t3;
	a0 = (u32)((s32)a0 * (s32)s2);
	a0 = a0 + (u32)8;
	a0 = (u32)((s32)a0 >> 4);
	a0 = a0 + t3;
	a0 = (u32)((s32)a0 * (s32)t1);
	t3 = vf_lw((sp + 60U));
	a0 = a0 + (u32)127;
	s2 = a0 << 8;
	a0 = s2 + a0;
	a0 = a3 + a0;
	a0 = (a0 >> 16) & 0xffU;
	vd_sb((t3 + (u32)0), a0, 295432U);
	vd_sb((t8 + (u32)0), a0, 295436U);
	a0 = vf_lw((sp + 24U));
	t3 = vf_lw((sp + 24U));
	a0 = vd_lbu((a0 + (u32)0), 295448U);
	a0 = a0 + (u32)1;
	c = 1; vd_sb((t3 + (u32)0), a0, 295460U); if (c) goto L_410;
L_4ec:
	a0 = (u32)((s32)s1 >> 4);
	a0 = t5 + a0;
	t8 = vd_lbu((a0 + (u32)0), 295472U);
	a0 = vd_lbu((a0 + (u32)1), 295476U);
	s1 = s1 & 15U;
	a0 = a0 - t8;
	a0 = (u32)((s32)a0 * (s32)s1);
	a0 = a0 + (u32)8;
	a0 = (u32)((s32)a0 >> 4);
	a0 = a0 + t8;
	a0 = (u32)((s32)a0 * (s32)t1);
	a0 = a0 + (u32)127;
	t8 = a0 << 8;
	a0 = t8 + a0;
	a0 = a3 + a0;
	a0 = (a0 >> 16) & 0xffU;
	vd_sb((t3 + (u32)0), a0, 295528U);
	vd_sb((a2 + (u32)0), a0, 295532U);
	a0 = vd_lbu((s2 + (u32)0), 295536U);
	a0 = a0 + (u32)1;
	c = 1; vd_sb((s2 + (u32)0), a0, 295548U); if (c) goto L_42c;
L_544:
	a2 = (u32)((s32)v0 >> 4);
	a2 = t5 + a2;
	t8 = vd_lbu((a2 + (u32)0), 295560U);
	a2 = vd_lbu((a2 + (u32)1), 295564U);
	v0 = v0 & 15U;
	a2 = a2 - t8;
	v0 = (u32)((s32)a2 * (s32)v0);
	v0 = v0 + (u32)8;
	v0 = (u32)((s32)v0 >> 4);
	v0 = v0 + t8;
	v0 = (u32)((s32)v0 * (s32)t1);
	v0 = v0 + (u32)127;
	a2 = v0 << 8;
	v0 = a2 + v0;
	v0 = a3 + v0;
	v0 = (v0 >> 16) & 0xffU;
	vd_sb((s1 + (u32)0), v0, 295616U);
	vd_sb((t9 + (u32)0), v0, 295620U);
	v0 = vd_lbu((a0 + (u32)0), 295624U);
	v0 = v0 + (u32)1;
	c = 1; vd_sb((a0 + (u32)0), v0, 295636U); if (c) goto L_448;
L_59c:
	v0 = vd_lbu((a1 + (u32)0), 295640U);
	v0 = v0 & 1U;
	c = (v0 == 0); s2 = t7 + v1; if (c) goto L_5c0;
	v0 = vd_lbu((s2 + (u32)0), 295656U);
	vd_sb((t9 + (u32)0), v0, 295660U);
	vd_sb((a2 + (u32)0), v0, 295664U);
	c = 1; vd_sb((t8 + (u32)0), v0, 295672U); if (c) goto L_448;
L_5c0:
	v0 = (u32)((s32)v1 >> 4);
	v0 = t5 + v0;
	s1 = vd_lbu((v0 + (u32)0), 295684U);
	v0 = vd_lbu((v0 + (u32)1), 295688U);
	a0 = v1 & 15U;
	v0 = v0 - s1;
	v0 = (u32)((s32)v0 * (s32)a0);
	v0 = v0 + (u32)8;
	v0 = (u32)((s32)v0 >> 4);
	v0 = v0 + s1;
	v0 = (u32)((s32)v0 * (s32)t1);
	v0 = v0 + (u32)127;
	a0 = v0 << 8;
	v0 = a0 + v0;
	v0 = a3 + v0;
	v0 = (v0 >> 16) & 0xffU;
	vd_sb((s2 + (u32)0), v0, 295740U);
	vd_sb((t8 + (u32)0), v0, 295744U);
	vd_sb((a2 + (u32)0), v0, 295748U);
	vd_sb((t9 + (u32)0), v0, 295752U);
	v0 = vd_lbu((a1 + (u32)0), 295756U);
	v0 = v0 + (u32)1;
	c = 1; vd_sb((a1 + (u32)0), v0, 295768U); if (c) goto L_448;
L_620:
	v0 = vd_lbu((s5 + (u32)0), 295772U);
	a2 = (s32)v1 < (s32)v0;
	c = (a2 == 0);  if (c) goto L_644;
	v0 = vd_lbu((s4 + (u32)0), 295788U);
	v1 = s8 + s3;
L_638:
	vd_sb((v1 + (u32)0), v0, 295796U);
	c = 1; vd_sb((a0 + (u32)0), v0, 295804U); if (c) goto L_688;
L_644:
	t8 = vd_lbu((s5 + (u32)1), 295808U);
	a2 = (s32)v1 < (s32)t8;
	c = (a2 == 0); a2 = vf_lw((sp + 116U)); if (c) goto L_80c;
	v1 = v1 - v0;
	v0 = vf_lw((sp + 160U));
	t3 = (u32)((s32)v1 * (s32)v0);
	v0 = vf_lw((sp + 84U));
	v1 = t3 + a2;
	acc = vae_divs(v1, v0, 295844U);
	v0 = vd_lbu((s4 + (u32)0), 295848U);
	v1 = (u32)acc;
	v1 = v0 + v1;
L_678:
	v1 = v1 & 255U;
	v0 = s8 + s3;
L_680:
	vd_sb((v0 + (u32)0), v1, 295868U);
	vd_sb((a0 + (u32)0), v1, 295872U);
L_688:
	v0 = vd_lbu((a1 + (u32)0), 295876U);
	v0 = v0 + (u32)16;
	vd_sb((a1 + (u32)0), v0, 295884U);
L_694:
	v0 = (u32)18;
	s3 = s3 + (u32)1;
	c = (s3 != v0); t4 = t4 + (u32)1; if (c) goto L_208;
	v0 = vf_lw((sp + 52U));
	t2 = t2 + (u32)18;
	v0 = v0 + (u32)1;
	vf_sw((sp + 52U), v0);
	v0 = vf_lw((sp + 40U));
	v0 = v0 + (u32)18;
	vf_sw((sp + 40U), v0);
	v0 = vf_lw((sp + 20U));
	v0 = v0 + (u32)18;
	vf_sw((sp + 20U), v0);
	v0 = vf_lw((sp + 16U));
	v0 = v0 + (u32)18;
	vf_sw((sp + 16U), v0);
	v0 = vf_lw((sp + 28U));
	v0 = v0 + (u32)72;
	vf_sw((sp + 28U), v0);
	v0 = vf_lw((sp + 36U));
	v0 = v0 + (u32)72;
	vf_sw((sp + 36U), v0);
	v0 = vf_lw((sp + 32U));
	v0 = v0 + (u32)72;
	vf_sw((sp + 32U), v0);
	v0 = vf_lw((sp + 56U));
	v0 = v0 + (u32)36;
	vf_sw((sp + 56U), v0);
	v0 = (u32)180;
	c = (t2 != v0); s8 = s8 + (u32)18; if (c) goto L_1e4;
	v1 = vf_lw((sp + 152U));
	v0 = (u32)1;
	c = (v1 != v0); v1 = vf_lw((sp + 156U)); if (c) goto L_ab8;
	v0 = vf_lw((sp + 104U));
	s1 = s7;
	t9 = s7;
	v0 = v0 << 4;
	vf_sw((sp + 16U), v0);
	v0 = vf_lw((sp + 108U));
	a3 = 0U;
	s8 = (u32)2;
	s2 = v0 << 2;
	v0 = vf_lw((sp + 112U));
	t5 = (u32)18;
	ra = v0 << 6;
	v0 = vf_lw((sp + 68U));
	s4 = v0 + (u32)72;
	v0 = ra - s2;
	vf_sw((sp + 32U), v0);
L_764:
	t3 = (s32)a3 < (s32)2;
	v0 = s8;
	if (t3 == 0) v0 = a3;
	t3 = v0;
	t1 = (s32)a3 < (s32)8;
	v0 = (u32)7;
	if (t1 != 0) v0 = a3;
	t6 = t3 + (u32)-2;
	t1 = v0 + (u32)2;
	v0 = t1 - t6;
	v0 = v0 + (u32)1;
	vf_sw((sp + 20U), v0);
	v0 = (u32)((s32)t6 * (s32)t5);
	a1 = 0U;
	vf_sw((sp + 24U), v0);
	a2 = (s32)a1 < (s32)2;
L_7a4:
	v0 = s8;
	if (a2 == 0) v0 = a1;
	a2 = v0;
	t2 = (s32)a1 < (s32)16;
	v0 = (u32)15;
	if (t2 != 0) v0 = a1;
	v1 = vf_lw((sp + 20U));
	a2 = a2 + (u32)-2;
	t2 = v0 + (u32)2;
	v0 = t2 - a2;
	v0 = v0 + (u32)1;
	v0 = (u32)((s32)v0 * (s32)v1);
	v1 = vf_lw((sp + 24U));
	t7 = t6;
	t4 = 0U;
	s5 = v1 + a2;
	v1 = 0U;
L_7e8:
	a0 = (s32)t1 < (s32)t7;
	c = (a0 != 0); a0 = t7 - t3; if (c) goto L_978;
	s3 = a2;
	t8 = (u32)((s32)a0 * (s32)t5);
	a0 = t8 + s5;
	a0 = a0 << 1;
	c = 1; a0 = a0 + s4; if (c) goto L_95c;
L_80c:
	a2 = vd_lbu((s5 + (u32)2), 296264U);
	v0 = (s32)v1 < (s32)a2;
	c = (v0 == 0); v0 = vf_lw((sp + 164U)); if (c) goto L_844;
	v1 = v1 - t8;
	a2 = vf_lw((sp + 120U));
	t3 = (u32)((s32)v1 * (s32)v0);
	v0 = vf_lw((sp + 88U));
	t8 = vd_lbu((s4 + (u32)1), 296296U);
	v1 = t3 + a2;
	acc = vae_divs(v1, v0, 296304U);
	v1 = (u32)acc;
	c = 1; v1 = t8 + v1; if (c) goto L_678;
L_844:
	t8 = vd_lbu((s5 + (u32)3), 296320U);
	v0 = (s32)v1 < (s32)t8;
	c = (v0 == 0); v0 = vf_lw((sp + 168U)); if (c) goto L_87c;
	v1 = v1 - a2;
	a2 = vf_lw((sp + 124U));
	t3 = (u32)((s32)v1 * (s32)v0);
	v0 = vf_lw((sp + 92U));
	v1 = t3 + a2;
	acc = vae_divs(v1, v0, 296356U);
	a2 = vd_lbu((s4 + (u32)2), 296360U);
	v1 = (u32)acc;
	c = 1; v1 = a2 + v1; if (c) goto L_678;
L_87c:
	v0 = vd_lbu((s5 + (u32)4), 296376U);
	v0 = (s32)v1 < (s32)v0;
	c = (v0 == 0); a2 = vf_lw((sp + 128U)); if (c) goto L_8c0;
	v0 = vf_lw((sp + 172U));
	v1 = v1 - t8;
	t3 = (u32)((s32)v1 * (s32)v0);
	v0 = vf_lw((sp + 96U));
	t8 = vd_lbu((s4 + (u32)3), 296408U);
	v1 = t3 + a2;
	acc = vae_divs(v1, v0, 296416U);
	v0 = vf_lw((sp + 100U));
	v0 = v0 + s3;
	v1 = (u32)acc;
	v1 = t8 + v1;
	c = 1; v1 = v1 & 255U; if (c) goto L_680;
L_8c0:
	v1 = vf_lw((sp + 100U));
	v0 = vd_lbu((s4 + (u32)4), 296448U);
	c = 1; v1 = v1 + s3; if (c) goto L_638;
L_8d0:
	v0 = (u32)((s32)v1 >> 7);
	c = (v0 != 0);  if (c) goto L_920;
	a0 = (u32)((s32)v1 * (s32)v1);
	v0 = v1 << 1;
	a0 = (u32)((s32)a0 * (s32)v1);
	a0 = (u32)((s32)a0 >> 13);
	v0 = v0 - a0;
	a0 = 0U;
L_8f4:
	a1 = vf_lw((sp + 44U));
	a0 = (u32)((s32)a0 * (s32)a1);
	v0 = (u32)((s32)v0 * (s32)a1);
	a0 = (u32)((s32)a0 >> 7);
	vd_sb((t8 + (u32)0), a0, 296512U);
	v1 = (u32)((s32)v1 * (s32)a1);
	v0 = (u32)((s32)v0 >> 7);
	vd_sb((a2 + (u32)0), v0, 296524U);
	v0 = s8 + s3;
	c = 1; v1 = (u32)((s32)v1 >> 6); if (c) goto L_464;
L_920:
	v0 = (u32)255;
	v1 = v0 - v1;
	v0 = (u32)((s32)v1 * (s32)v1);
	a0 = v1 << 1;
	v0 = (u32)((s32)v0 * (s32)v1);
	v0 = (u32)((s32)v0 >> 13);
	a0 = a0 - v0;
	c = 1; v0 = 0U; if (c) goto L_8f4;
L_944:
	t8 = vd_lh((a0 + (u32)0), 296576U);
	c = ((s32)t8 <= 0); t4 = t4 + t8; if (c) goto L_970;
	v1 = v1 + t8;
L_954:
	s3 = s3 + (u32)1;
	a0 = a0 + (u32)2;
L_95c:
	t8 = (s32)t2 < (s32)s3;
	c = (t8 == 0);  if (c) goto L_944;
	c = 1; t7 = t7 + (u32)1; if (c) goto L_7e8;
L_970:
	c = 1; v1 = v1 - t8; if (c) goto L_954;
L_978:
	acc = vae_divs(t4, v0, 296628U);
	v1 = v1 << 6;
	t4 = t6;
	s3 = (u32)acc;
	acc = vae_divs(v1, v0, 296644U);
	v1 = (u32)acc;
	vf_sw((sp + 28U), v1);
	v1 = 0U;
L_998:
	a0 = (s32)t1 < (s32)t4;
	c = (a0 != 0);  if (c) goto L_9e8;
	a0 = t4 - t3;
	t7 = (u32)((s32)a0 * (s32)t5);
	a0 = t7 + s5;
	a0 = a0 << 1;
	a0 = a0 + s4;
	c = 1; t7 = a2; if (c) goto L_9d4;
L_9c0:
	v1 = vd_lh((a0 + (u32)0), 296700U);
	t7 = t7 + (u32)1;
	a0 = a0 + (u32)2;
	v1 = v1 - s3;
	v1 = (u32)((s32)v1 * (s32)v1);
L_9d4:
	t8 = (s32)t2 < (s32)t7;
	c = (t8 == 0);  if (c) goto L_9c0;
	c = 1; t4 = t4 + (u32)1; if (c) goto L_998;
L_9e8:
	acc = vae_divs(v1, v0, 296740U);
	v1 = vf_lw((sp + 16U));
	v0 = (u32)acc;
	v0 = v0 + v1;
	v1 = vf_lw((sp + 28U));
	v0 = (u32)((s32)v0 * (s32)v1);
	v1 = vf_lw((sp + 16U));
	acc = vae_divs(v0, v1, 296768U);
	v0 = (u32)acc;
	a2 = (s32)ra < (s32)v0;
	c = (a2 == 0); a0 = t9 + a1; if (c) goto L_a24;
	v0 = (u32)-1;
L_a1c:
	c = 1; vd_sb((a0 + (u32)0), v0, 296796U); if (c) goto L_a34;
L_a24:
	a2 = (s32)v0 < (s32)s2;
	c = (a2 == 0); v1 = vf_lw((sp + 32U)); if (c) goto L_b2c;
	vd_sb((a0 + (u32)0), 0U, 296812U);
L_a34:
	a1 = a1 + (u32)1;
	c = (a1 != t5); a2 = (s32)a1 < (s32)2; if (c) goto L_7a4;
	v0 = (u32)10;
	a3 = a3 + (u32)1;
	c = (a3 != v0); t9 = t9 + (u32)18; if (c) goto L_764;
	v0 = 0;
	a1 = s7;
	a0 = s7;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_max_filter + 0U);
	tg = v0; vf_sw((sp + 16U), t0); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 296860U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	a1 = s7;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_img_filter9 + 0U);
	tg = v0; a2 = s0 + (u32)2381; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 296880U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t0 = vf_lw((sp + 16U));
	s7 = s7 + (u32)180;
	v1 = (u32)256;
L_a88:
	v0 = vd_lbu((s1 + (u32)0), 296900U);
	c = (v0 == 0); v0 = v1 - v0; if (c) goto L_aa4;
	a0 = vd_lbu((t0 + (u32)0), 296912U);
	v0 = (u32)((s32)v0 * (s32)a0);
	v0 = (u32)((s32)v0 >> 8);
	vd_sb((t0 + (u32)0), v0, 296924U);
L_aa4:
	s1 = s1 + (u32)1;
	c = (s7 != s1); t0 = t0 + (u32)1; if (c) goto L_a88;
	v1 = vf_lw((sp + 156U));
	v0 = (u32)1;
L_ab8:
	c = (v1 != v0); ra = vf_lw((sp + 260U)); if (c) goto L_ba0;
	v0 = vf_lw((sp + 80U));
	s1 = 0;
	s0 = s0 + (u32)2390;
	s1 = s1 + ((u32)(uintptr_t)vae_tisp_defog_img_filter25 + 0U);
	a1 = s6;
	c = (v0 != 0); a2 = s0; if (c) goto L_b40;
	tg = s1; a0 = s6; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 296984U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vf_lw((sp + 72U));
	tg = s1; a0 = a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 296996U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = vf_lw((sp + 76U));
	ra = vf_lw((sp + 260U));
	s8 = vf_lw((sp + 256U));
	s7 = vf_lw((sp + 252U));
	s6 = vf_lw((sp + 248U));
	s5 = vf_lw((sp + 244U));
	s4 = vf_lw((sp + 240U));
	s3 = vf_lw((sp + 236U));
	s2 = vf_lw((sp + 232U));
	s0 = vf_lw((sp + 224U));
	t9 = s1;
	s1 = vf_lw((sp + 228U));
	a0 = a1;
	tg = t9;  return vae_call(tg, a0, a1, a2, a3, csp, 297056U);
L_b2c:
	v0 = v0 - s2;
	v0 = v0 << 8;
	acc = vae_divs(v0, v1, 297072U);
	c = 1; v0 = (u32)acc; if (c) goto L_a1c;
L_b40:
	tg = s1; a0 = s6; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297084U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = vf_lw((sp + 72U));
	s0 = 0;
	a1 = s6;
	s0 = s0 + ((u32)(uintptr_t)vae_x_memcpy + 0U);
	tg = s0; a2 = (u32)180; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297108U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = vf_lw((sp + 76U));
	ra = vf_lw((sp + 260U));
	s8 = vf_lw((sp + 256U));
	s7 = vf_lw((sp + 252U));
	s5 = vf_lw((sp + 244U));
	s4 = vf_lw((sp + 240U));
	s3 = vf_lw((sp + 236U));
	s2 = vf_lw((sp + 232U));
	s1 = vf_lw((sp + 228U));
	a1 = s6;
	t9 = s0;
	s6 = vf_lw((sp + 248U));
	s0 = vf_lw((sp + 224U));
	a2 = (u32)180;
	tg = t9;  return vae_call(tg, a0, a1, a2, a3, csp, 297172U);
L_ba0:
	s8 = vf_lw((sp + 256U));
	s7 = vf_lw((sp + 252U));
	s6 = vf_lw((sp + 248U));
	s5 = vf_lw((sp + 244U));
	s4 = vf_lw((sp + 240U));
	s3 = vf_lw((sp + 236U));
	s2 = vf_lw((sp + 232U));
	s1 = vf_lw((sp + 228U));
	s0 = vf_lw((sp + 224U));
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

