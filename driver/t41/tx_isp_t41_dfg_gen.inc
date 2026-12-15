/* T41 vendor defog chain, hand-maintained since 2026-12-15 (openimp #539 / #1480).
 * Started as the output of tools/t41_vae/gen_defog.sh (one C statement per instruction of the H20250310a
 * tx-isp-t41.ko, SDK build with symbols); the generator is retired for this file and must not
 * overwrite it.  Functions are rewritten one by one into readable C, each proven against the vendor
 * module (tools/ko_emu/oracle_t41_vae_direct_1480.py).  Bodies still in register form
 * (a0.., vframe, L_xx labels) are the not yet rewritten rest. */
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

/* OEM tisp_defog_deinit (.text+0x491e4, 85 insns, frame 40) */
u64 noinline vae_tisp_defog_deinit(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[11] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	vf_sw((sp + 20U), s0);
	s0 = 0;
	vf_sw((sp + 28U), s2);
	s0 = s0 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	s2 = a0 << 2;
	vf_sw((sp + 32U), s3);
	vf_sw((sp + 36U), ra);
	vf_sw((sp + 24U), s1);
	s3 = s2 + s0;
	v0 = vae_lw((s3 + (u32)0), 299532U);
	c = (v0 == 0); s1 = 0; if (c) goto L_fc;
	a0 = vae_lw((v0 + (u32)4), 299544U);
	c = (a0 == 0); s1 = s1 + ((u32)(uintptr_t)vae_x_private_kfree + 0U); if (c) goto L_54;
	tg = s1;  { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299556U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s3 + (u32)0), 299564U);
	vae_sw((v0 + (u32)4), 0U, 299568U);
	vae_sw((v0 + (u32)8), 0U, 299572U);
L_54:
	s3 = s0 + s2;
	v0 = vae_lw((s3 + (u32)0), 299580U);
	a0 = vae_lw((v0 + (u32)16), 299584U);
	c = (a0 == 0);  if (c) goto L_80;
	tg = s1;  { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299596U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s3 + (u32)0), 299604U);
	vae_sw((v0 + (u32)16), 0U, 299608U);
	s3 = s0 + s2;
	v0 = vae_lw((s3 + (u32)0), 299616U);
L_80:
	a0 = vae_lw((v0 + (u32)20), 299620U);
	c = (a0 == 0);  if (c) goto L_9c;
	tg = s1;  { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299632U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s3 + (u32)0), 299640U);
	vae_sw((v0 + (u32)20), 0U, 299644U);
L_9c:
	s3 = s0 + s2;
	v0 = vae_lw((s3 + (u32)0), 299652U);
	a0 = vae_lw((v0 + (u32)52), 299656U);
	c = (a0 == 0); v0 = 0; if (c) goto L_c8;
	v0 = v0 + ((u32)(uintptr_t)vae_x_private_vfree + 0U);
	tg = v0;  { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299672U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s3 + (u32)0), 299680U);
	vae_sw((v0 + (u32)52), 0U, 299684U);
	s3 = s0 + s2;
L_c8:
	v0 = vae_lw((s3 + (u32)0), 299692U);
	a0 = vae_lw((v0 + (u32)56), 299696U);
	c = (a0 == 0); v0 = 0; if (c) goto L_ec;
	v0 = v0 + ((u32)(uintptr_t)vae_x_private_vfree + 0U);
	tg = v0;  { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299712U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s3 + (u32)0), 299720U);
	vae_sw((v0 + (u32)56), 0U, 299724U);
L_ec:
	s0 = s0 + s2;
	tg = s1; a0 = vae_lw((s0 + (u32)0), 299736U); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299732U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	vae_sw((s0 + (u32)0), 0U, 299740U);
L_fc:
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)(dfg_tpm_cb) + 0U);
	v1 = vae_lw((v0 + (u32)120), 299752U);
	c = (v1 == 0);  if (c) goto L_114;
	vae_sw((v0 + (u32)120), 0U, 299764U);
L_114:
	v1 = vae_lw((v0 + (u32)124), 299768U);
	c = (v1 == 0);  if (c) goto L_124;
	vae_sw((v0 + (u32)124), 0U, 299780U);
L_124:
	v1 = vae_lw((v0 + (u32)128), 299784U);
	c = (v1 == 0); ra = vf_lw((sp + 36U)); if (c) goto L_138;
	vae_sw((v0 + (u32)128), 0U, 299796U);
	ra = vf_lw((sp + 36U));
L_138:
	s3 = vf_lw((sp + 32U));
	s2 = vf_lw((sp + 28U));
	s1 = vf_lw((sp + 24U));
	s0 = vf_lw((sp + 20U));
	v0 = 0U;
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_process (.text+0x48908, 43 insns, frame 40) */
u64 noinline vae_tisp_defog_process(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[11] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	vf_sw((sp + 20U), s0);
	s0 = a0 << 2;
	vf_sw((sp + 24U), s1);
	vf_sw((sp + 36U), ra);
	vf_sw((sp + 32U), s3);
	vf_sw((sp + 28U), s2);
	s0 = s0 + v0;
	v0 = vd_lw((s0 + (u32)0), 297264U);
	s3 = vd_lw((v0 + (u32)12), 297268U);
	s2 = vd_lw((v0 + (u32)16), 297272U);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_update_trans_k + 0U);
	tg = v0; s1 = a0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297284U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + (u32)0), 297292U);
	v0 = vd_lw((v0 + (u32)40), 297296U);
	v0 = v0 < (u32)2;
	c = (v0 != 0);  if (c) goto L_a4;
	v0 = vd_lbu((s3 + (u32)119), 297312U);
	vd_sb((s2 + (u32)2420), v0, 297316U);
L_60:
	v0 = 0;
	a1 = s2;
	v0 = v0 + ((u32)(uintptr_t)vae_Tiziano_defog_soft + 0U);
	tg = v0; a0 = s1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297332U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para3 + 0U);
	tg = v0; a0 = s1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297348U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	ra = vf_lw((sp + 36U));
	s3 = vf_lw((sp + 32U));
	s2 = vf_lw((sp + 28U));
	s1 = vf_lw((sp + 24U));
	s0 = vf_lw((sp + 20U));
	v0 = 0U;
	 return ((u64)v1 << 32) | v0;
L_a4:
	c = 1; vd_sb((s2 + (u32)2420), 0U, 297392U); if (c) goto L_60;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_interrupt_static (.text+0x48a1c, 111 insns, frame 80) */
u64 noinline vae_tisp_defog_interrupt_static(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[21] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_x_system_reg_read + 0U);
	vf_sw((sp + 72U), s2);
	vf_sw((sp + 68U), s1);
	vf_sw((sp + 64U), s0);
	vf_sw((sp + 76U), ra);
	s1 = a0;
	tg = v0; a0 = (u32)49844; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297532U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	s0 = 0;
	s2 = v0;
	v0 = vd_lw((s0 + ((u32)(uintptr_t)(dfg_bss) + 240U)), 297548U);
	v1 = vd_lw((v0 + (u32)8), 297552U);
	c = (v1 != s2); v1 = vd_lw((s0 + ((u32)(uintptr_t)(dfg_bss) + 240U)), 297560U); if (c) goto L_78;
	a1 = vd_lw((v0 + (u32)4), 297564U);
	v0 = 0;
	a0 = 0U;
	v0 = v0 + ((u32)(uintptr_t)vae_x_private_dma_cache_sync + 0U);
	a3 = 0U;
	tg = v0; a2 = (u32)2048; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297584U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + ((u32)(uintptr_t)(dfg_bss) + 240U)), 297592U);
	a1 = vd_lw((v0 + (u32)4), 297596U);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_get_data + 0U);
	tg = v0; a0 = s1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297608U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + ((u32)(uintptr_t)(dfg_bss) + 240U)), 297616U);
L_78:
	v0 = vd_lw((v1 + (u32)8), 297620U);
	v0 = v0 + (u32)2048;
	c = (v0 != s2); v0 = 0; if (c) goto L_c0;
	a1 = vd_lw((v1 + (u32)4), 297636U);
	a0 = 0U;
	v0 = v0 + ((u32)(uintptr_t)vae_x_private_dma_cache_sync + 0U);
	a1 = a1 + (u32)2048;
	a3 = 0U;
	tg = v0; a2 = (u32)2048; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297656U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + ((u32)(uintptr_t)(dfg_bss) + 240U)), 297664U);
	a0 = s1;
	a1 = vd_lw((v0 + (u32)4), 297672U);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_get_data + 0U);
	tg = v0; a1 = a1 + (u32)2048; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297684U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
L_c0:
	v1 = vd_lw((s0 + ((u32)(uintptr_t)(dfg_bss) + 240U)), 297692U);
	v0 = vd_lw((v1 + (u32)8), 297696U);
	v0 = v0 + (u32)4096;
	c = (v0 != s2); v0 = 0; if (c) goto L_110;
	a1 = vd_lw((v1 + (u32)4), 297712U);
	a0 = 0U;
	v0 = v0 + ((u32)(uintptr_t)vae_x_private_dma_cache_sync + 0U);
	a1 = a1 + (u32)4096;
	a3 = 0U;
	tg = v0; a2 = (u32)2048; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297732U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + ((u32)(uintptr_t)(dfg_bss) + 240U)), 297740U);
	a0 = s1;
	a1 = vd_lw((v0 + (u32)4), 297748U);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_get_data + 0U);
	tg = v0; a1 = a1 + (u32)4096; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297760U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v1 = vd_lw((s0 + ((u32)(uintptr_t)(dfg_bss) + 240U)), 297768U);
L_110:
	v0 = vd_lw((v1 + (u32)8), 297772U);
	v0 = v0 + (u32)6144;
	c = (v0 != s2); v0 = 0; if (c) goto L_158;
	a1 = vd_lw((v1 + (u32)4), 297788U);
	a0 = 0U;
	v0 = v0 + ((u32)(uintptr_t)vae_x_private_dma_cache_sync + 0U);
	a1 = a1 + (u32)6144;
	a3 = 0U;
	tg = v0; a2 = (u32)2048; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297808U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lw((s0 + ((u32)(uintptr_t)(dfg_bss) + 240U)), 297816U);
	a0 = s1;
	a1 = vd_lw((v0 + (u32)4), 297824U);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_get_data + 0U);
	tg = v0; a1 = a1 + (u32)6144; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297836U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
L_158:
	s1 = s1 << 2;
	s0 = s0 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	s0 = s1 + s0;
	v0 = vd_lw((s0 + (u32)0), 297856U);
	a1 = (u32)1;
	a0 = vd_lw((v0 + (u32)40), 297864U);
	a2 = a0 >> 30;
	c = (a2 == a1); v1 = (u32)255; if (c) goto L_180;
	v1 = a0 + (u32)1;
L_180:
	vd_sw((v0 + (u32)40), v1, 297884U);
	v0 = (u32)3;
	vf_sw((sp + 24U), v0);
	v0 = 0;
	a1 = sp + 16U;
	v0 = v0 + ((u32)(uintptr_t)vae_x_tisp_event_push + 0U);
	tg = v0; a0 = 0U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 297908U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	ra = vf_lw((sp + 76U));
	s2 = vf_lw((sp + 72U));
	s1 = vf_lw((sp + 68U));
	s0 = vf_lw((sp + 64U));
	v0 = (u32)1;
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_ev_update (.text+0x49338, 27 insns, frame 0) */
u64 noinline vae_tisp_defog_ev_update(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[2] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = a3 << 22;
	a2 = a2 >> 10;
	a2 = v0 | a2;
	a3 = a3 >> 10;
	v0 = (u32)-1;
	v1 = 0;
	v1 = v1 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	if (a3 != 0) a2 = v0;
	v0 = a0 << 2;
	v0 = v0 + v1;
	v0 = vd_lw((v0 + (u32)0), 299872U);
	v1 = vd_lw((v0 + (u32)24), 299876U);
	c = (v1 == a2);  if (c) goto L_64;
	vd_sw((csp + 20U), ra, 299892U);
	vd_sw((v0 + (u32)24), a2, 299896U);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_update_trans_k + 0U);
	tg = v0;  { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299908U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	ra = vd_lw((csp + 20U), 299916U);
	v0 = 0U;
	 return ((u64)v1 << 32) | v0;
L_64:
	v0 = 0U; return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_wdr_en (.text+0x493a4, 19 insns, frame 24) */
u64 noinline vae_tisp_defog_wdr_en(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[7] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	a0 = a0 << 2;
	a0 = a0 + v0;
	vf_sw((sp + 20U), ra);
	v0 = vae_lw((a0 + (u32)0), 299964U);
	a2 = (u32)180;
	a0 = vae_lw((v0 + (u32)16), 299972U);
	vae_sw((v0 + (u32)36), a1, 299976U);
	v0 = 0;
	a1 = 0U;
	v0 = v0 + ((u32)(uintptr_t)vae_x_memset + 0U);
	tg = v0; a0 = a0 + (u32)3178; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 299992U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	ra = vf_lw((sp + 20U));
	v0 = 0U;
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_dn_params_refresh (.text+0x493f0, 227 insns, frame 384) */
u64 noinline vae_tisp_defog_dn_params_refresh(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[97] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	vf_sw((sp + 352U), s2);
	s2 = 0;
	s2 = s2 + ((u32)(uintptr_t)vae_x_memset + 0U);
	vf_sw((sp + 368U), s6);
	vf_sw((sp + 360U), s4);
	vae_sw((csp + 4U), a1, 300040U);
	vf_sw((sp + 340U), a2);
	a1 = 0U;
	a2 = (u32)48;
	s6 = a0 << 2;
	s4 = a0;
	a0 = sp + 104U;
	vf_sw((sp + 380U), ra);
	vf_sw((sp + 336U), a3);
	vf_sw((sp + 376U), s8);
	vf_sw((sp + 372U), s7);
	vf_sw((sp + 364U), s5);
	vf_sw((sp + 356U), s3);
	vf_sw((sp + 348U), s1);
	tg = s2; vf_sw((sp + 344U), s0); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300096U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = (u32)62;
	a1 = 0U;
	tg = s2; a0 = sp + 40U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300112U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = (u32)32;
	a1 = 0U;
	tg = s2; a0 = sp + 280U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300128U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = (u32)32;
	a1 = 0U;
	tg = s2; a0 = sp + 248U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300144U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = (u32)32;
	a1 = 0U;
	tg = s2; a0 = sp + 216U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300160U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	s3 = 0;
	a2 = (u32)32;
	a1 = 0U;
	tg = s2; a0 = sp + 184U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300180U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	s3 = s3 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	a2 = (u32)32;
	a1 = 0U;
	tg = s2; a0 = sp + 152U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300200U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t4 = s6 + s3;
	v0 = vae_lw((t4 + (u32)0), 300212U);
	s1 = 0;
	s1 = s1 + ((u32)(uintptr_t)vae_x_memcpy + 0U);
	s0 = vae_lw((v0 + (u32)12), 300224U);
	a2 = (u32)48;
	a0 = sp + 104U;
	a3 = s0 + (u32)4;
	a1 = a3;
	vf_sw((sp + 332U), t4);
	vf_sw((sp + 328U), a3);
	tg = s1; s5 = vae_lw((v0 + (u32)16), 300256U); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300252U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t3 = s0 + (u32)52;
	a1 = t3;
	a2 = (u32)62;
	a0 = sp + 40U;
	tg = s1; vf_sw((sp + 324U), t3); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300276U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t2 = s0 + (u32)462;
	a1 = t2;
	a2 = (u32)32;
	a0 = sp + 280U;
	tg = s1; vf_sw((sp + 320U), t2); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300300U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t1 = s0 + (u32)494;
	a1 = t1;
	a2 = (u32)32;
	a0 = sp + 248U;
	tg = s1; vf_sw((sp + 316U), t1); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300324U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t0 = s0 + (u32)526;
	a1 = t0;
	a2 = (u32)32;
	a0 = sp + 216U;
	s7 = s0 + (u32)558;
	vf_sw((sp + 312U), t0);
	tg = s1; s8 = s0 + (u32)590; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300356U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = (u32)32;
	a1 = s7;
	tg = s1; a0 = sp + 184U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300372U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = (u32)32;
	a0 = sp + 152U;
	tg = s1; a1 = s8; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300388U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t4 = vf_lw((sp + 332U));
	a2 = vae_lbu((s0 + (u32)461), 300400U);
	t0 = vf_lw((sp + 312U));
	v0 = vae_lw((t4 + (u32)0), 300408U);
	t1 = vf_lw((sp + 316U));
	t2 = vf_lw((sp + 320U));
	a0 = vae_lbu((v0 + (u32)44), 300420U);
	t3 = vf_lw((sp + 324U));
	c = (a0 == a2); a3 = vf_lw((sp + 328U)); if (c) goto L_2f4;
	t6 = vf_lw((sp + 340U));
	t5 = vf_lw((sp + 336U));
	vae_sb((v0 + (u32)44), a2, 300444U);
	v0 = 0;
	a0 = t5;
	v0 = v0 + ((u32)(uintptr_t)vae_defog_count_weight35abc + 0U);
	vf_sw((sp + 36U), s8);
	vf_sw((sp + 32U), s7);
	vf_sw((sp + 28U), t0);
	vf_sw((sp + 24U), t1);
	vf_sw((sp + 20U), t2);
	vf_sw((sp + 16U), t3);
	tg = v0; a1 = t6; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300484U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para1 + 0U);
	tg = v0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300500U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lbu((s0 + (u32)622), 300508U);
L_1f0:
	c = (v0 != 0); v0 = s3 + s6; if (c) goto L_204;
	v0 = vae_lw((v0 + (u32)0), 300520U);
	v0 = vae_lw((v0 + (u32)24), 300524U);
	vae_sw((s0 + (u32)0), v0, 300528U);
L_204:
	v0 = s0 + (u32)180;
	a0 = vae_lw((s0 + (u32)0), 300536U);
	vf_sw((sp + 28U), v0);
	v0 = s0 + (u32)716;
	vf_sw((sp + 24U), v0);
	v0 = s0 + (u32)707;
	vf_sw((sp + 20U), v0);
	v0 = s0 + (u32)698;
	vf_sw((sp + 16U), v0);
	v0 = 0;
	a3 = s0 + (u32)689;
	a2 = s0 + (u32)680;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_interp_trans_k + 0U);
	tg = v0; a1 = s0 + (u32)644; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300584U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_update_reg_para2 + 0U);
	tg = v0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300600U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para2 + 0U);
	tg = v0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300616U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = s5 + (u32)2458;
	a2 = (u32)180;
	tg = s2; a1 = (u32)128; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300632U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = s5 + (u32)2638;
	a2 = (u32)180;
	tg = s2; a1 = (u32)128; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300648U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = s5 + (u32)2818;
	a2 = (u32)180;
	tg = s2; a1 = (u32)128; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300664U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = s5 + (u32)2998;
	a2 = (u32)180;
	tg = s2; a1 = 0U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300680U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	s3 = s3 + s6;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para3 + 0U);
	tg = v0; a0 = s4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300700U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s3 + (u32)0), 300708U);
	v1 = vae_lw((csp + 4U), 300712U);
	vae_sw((v0 + (u32)48), v1, 300716U);
	ra = vf_lw((sp + 380U));
	s8 = vf_lw((sp + 376U));
	s7 = vf_lw((sp + 372U));
	s6 = vf_lw((sp + 368U));
	s5 = vf_lw((sp + 364U));
	s4 = vf_lw((sp + 360U));
	s3 = vf_lw((sp + 356U));
	s2 = vf_lw((sp + 352U));
	s1 = vf_lw((sp + 348U));
	s0 = vf_lw((sp + 344U));
	v0 = 0U;
	 return ((u64)v1 << 32) | v0;
L_2f4:
	a0 = a3;
	a1 = sp + 104U;
	a2 = (u32)48;
	vf_sw((sp + 324U), t0);
	vf_sw((sp + 320U), t1);
	vf_sw((sp + 316U), t2);
	tg = s1; vf_sw((sp + 312U), t3); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300796U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t3 = vf_lw((sp + 312U));
	a1 = sp + 40U;
	a2 = (u32)62;
	tg = s1; a0 = t3; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300816U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t2 = vf_lw((sp + 316U));
	a1 = sp + 280U;
	a2 = (u32)32;
	tg = s1; a0 = t2; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300836U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t1 = vf_lw((sp + 320U));
	a1 = sp + 248U;
	a2 = (u32)32;
	tg = s1; a0 = t1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300856U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	t0 = vf_lw((sp + 324U));
	a1 = sp + 216U;
	a2 = (u32)32;
	tg = s1; a0 = t0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300876U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = s7;
	a1 = sp + 184U;
	tg = s1; a2 = (u32)32; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300892U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = (u32)32;
	a0 = s8;
	tg = s1; a1 = sp + 152U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300908U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	c = 1; v0 = vae_lbu((s0 + (u32)622), 300920U); if (c) goto L_1f0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_param_array_get (.text+0x4977c, 23 insns, frame 24) */
u64 noinline vae_tisp_defog_param_array_get(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[7] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	a0 = a0 << 2;
	a0 = a0 + v0;
	vf_sw((sp + 16U), s0);
	vf_sw((sp + 20U), ra);
	v0 = vae_lw((a0 + (u32)0), 300952U);
	v1 = a1;
	s0 = a2;
	a1 = vae_lw((v0 + (u32)12), 300964U);
	v0 = 0;
	a2 = (u32)728;
	v0 = v0 + ((u32)(uintptr_t)vae_x_memcpy + 0U);
	tg = v0; a0 = v1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 300980U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = (u32)728;
	vae_sw((s0 + (u32)0), v0, 300992U);
	ra = vf_lw((sp + 20U));
	s0 = vf_lw((sp + 16U));
	v0 = 0U;
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_param_array_set (.text+0x497d8, 121 insns, frame 72) */
u64 noinline vae_tisp_defog_param_array_set(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[19] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	vf_sw((sp + 48U), s2);
	s2 = 0;
	vf_sw((sp + 64U), s6);
	s2 = s2 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	s6 = a0 << 2;
	vf_sw((sp + 56U), s4);
	vf_sw((sp + 52U), s3);
	vf_sw((sp + 44U), s1);
	vf_sw((sp + 68U), ra);
	vf_sw((sp + 60U), s5);
	vf_sw((sp + 40U), s0);
	s4 = s6 + s2;
	v0 = vae_lw((s4 + (u32)0), 301068U);
	a2 = (u32)728;
	s3 = a0;
	s0 = vae_lw((v0 + (u32)12), 301080U);
	s5 = vae_lw((v0 + (u32)16), 301084U);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_x_memcpy + 0U);
	tg = v0; a0 = s0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301096U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s4 + (u32)0), 301104U);
	s1 = 0;
	v1 = vae_lbu((v0 + (u32)44), 301112U);
	v0 = vae_lbu((s0 + (u32)461), 301116U);
	c = (v1 == v0); s1 = s1 + ((u32)(uintptr_t)vae_x_isp_printf + 0U); if (c) goto L_100;
	a1 = 0;
	a1 = a1 + ((u32)(uintptr_t)vae_str);
	tg = s1; a0 = 0U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301136U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s4 + (u32)0), 301144U);
	a3 = vae_lbu((s0 + (u32)461), 301148U);
	a1 = 0;
	a2 = vae_lbu((v0 + (u32)44), 301156U);
	a1 = a1 + ((u32)(uintptr_t)vae_str);
	tg = s1; a0 = 0U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301164U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s4 + (u32)0), 301172U);
	a2 = vae_lbu((s0 + (u32)461), 301176U);
	a0 = vae_lw((v0 + (u32)28), 301180U);
	vae_sb((v0 + (u32)44), a2, 301184U);
	a1 = vae_lw((v0 + (u32)32), 301188U);
	v0 = s0 + (u32)590;
	vf_sw((sp + 36U), v0);
	v0 = s0 + (u32)558;
	vf_sw((sp + 32U), v0);
	v0 = s0 + (u32)526;
	vf_sw((sp + 28U), v0);
	v0 = s0 + (u32)494;
	vf_sw((sp + 24U), v0);
	v0 = s0 + (u32)462;
	vf_sw((sp + 20U), v0);
	v0 = s0 + (u32)52;
	vf_sw((sp + 16U), v0);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_defog_count_weight35abc + 0U);
	tg = v0; a3 = s0 + (u32)4; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301248U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para1 + 0U);
	tg = v0; a0 = s3; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301264U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
L_100:
	v0 = vae_lbu((s0 + (u32)622), 301272U);
	c = (v0 != 0);  if (c) goto L_1cc;
	a1 = 0;
	a1 = a1 + ((u32)(uintptr_t)vae_str);
	a0 = 0U;
	tg = s1; s2 = s2 + s6; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301296U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lw((s2 + (u32)0), 301304U);
	v0 = vae_lw((v0 + (u32)24), 301308U);
	vae_sw((s0 + (u32)0), v0, 301312U);
	v0 = s0 + (u32)180;
L_130:
	a0 = vae_lw((s0 + (u32)0), 301320U);
	vf_sw((sp + 28U), v0);
	v0 = s0 + (u32)716;
	vf_sw((sp + 24U), v0);
	v0 = s0 + (u32)707;
	vf_sw((sp + 20U), v0);
	v0 = s0 + (u32)698;
	vf_sw((sp + 16U), v0);
	v0 = 0;
	a3 = s0 + (u32)689;
	a2 = s0 + (u32)680;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_interp_trans_k + 0U);
	tg = v0; a1 = s0 + (u32)644; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301368U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	a2 = (u32)256;
	a1 = 0U;
	v0 = v0 + ((u32)(uintptr_t)vae_x_memset + 0U);
	tg = v0; a0 = s5 + (u32)3178; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301392U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_update_reg_para2 + 0U);
	tg = v0; a0 = s3; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301408U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para2 + 0U);
	tg = v0; a0 = s3; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301424U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	ra = vf_lw((sp + 68U));
	s6 = vf_lw((sp + 64U));
	s5 = vf_lw((sp + 60U));
	s4 = vf_lw((sp + 56U));
	s3 = vf_lw((sp + 52U));
	s2 = vf_lw((sp + 48U));
	s1 = vf_lw((sp + 44U));
	s0 = vf_lw((sp + 40U));
	v0 = 0U;
	 return ((u64)v1 << 32) | v0;
L_1cc:
	a1 = 0;
	a1 = a1 + ((u32)(uintptr_t)vae_str);
	tg = s1; a0 = 0U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301484U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	c = 1; v0 = s0 + (u32)180; if (c) goto L_130;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_api_set_strength (.text+0x499bc, 2 insns, frame 0) */
u64 noinline vae_tisp_defog_api_set_strength(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[2] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = 0U; return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_api_get_strength (.text+0x499c4, 2 insns, frame 0) */
u64 noinline vae_tisp_defog_api_get_strength(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[2] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = 0U; return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_strength_itp (.text+0x499cc, 36 insns, frame 0) */
u64 noinline vae_tisp_defog_strength_itp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[2] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v1 = a0;
	a0 = a2;
	a2 = (u32)(s32)(signed char)v1;
	c = ((s32)a2 < 0); v0 = a0; if (c) goto L_3c;
	a2 = a1 + (u32)9;
L_18:
	a0 = vae_lbu((a1 + (u32)0), 301540U);
	a1 = a1 + (u32)1;
	v0 = v0 + (u32)1;
	a0 = (u32)((s32)a0 * (s32)v1);
	a0 = (u32)((s32)a0 >> 7);
	c = (a2 != a1); vae_sb((v0 + (u32)-1), a0, 301564U); if (c) goto L_18;
	 return ((u64)v1 << 32) | v0;
L_3c:
	a2 = (u32)128;
	c = (v1 == a2); a2 = a1 + (u32)9; if (c) goto L_80;
	a0 = ~(0U | v1);
	a0 = a0 & 255U;
L_50:
	v1 = vae_lbu((a1 + (u32)0), 301596U);
	a1 = a1 + (u32)1;
	v0 = v0 + (u32)1;
	v1 = ~(0U | v1);
	v1 = v1 & 255U;
	v1 = (u32)((s32)v1 * (s32)a0);
	v1 = (u32)((s32)v1 >> 7);
	v1 = ~(0U | v1);
	c = (a1 != a2); vae_sb((v0 + (u32)-1), v1, 301632U); if (c) goto L_50;
	 return ((u64)v1 << 32) | v0;
L_80:
	t9 = 0;
	t9 = t9 + ((u32)(uintptr_t)vae_x_memcpy + 0U);
	tg = t9; a2 = (u32)9; return vae_call(tg, a0, a1, a2, a3, csp, 301652U);
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_s_defog_ratio (.text+0x49a5c, 153 insns, frame 88) */
u64 noinline vae_tisp_s_defog_ratio(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[23] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	vf_sw((sp + 60U), s3);
	s3 = 0;
	vf_sw((sp + 68U), s5);
	s3 = s3 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	s5 = a0 << 2;
	vf_sw((sp + 48U), s0);
	vf_sw((sp + 84U), ra);
	vf_sw((sp + 80U), s8);
	vf_sw((sp + 76U), s7);
	vf_sw((sp + 72U), s6);
	vf_sw((sp + 64U), s4);
	vf_sw((sp + 56U), s2);
	vf_sw((sp + 52U), s1);
	v0 = s5 + s3;
	v0 = vae_lw((v0 + (u32)0), 301720U);
	s0 = a0;
	v1 = vae_lw((v0 + (u32)16), 301728U);
	s6 = vae_lw((v0 + (u32)12), 301732U);
	v0 = vae_lw((v0 + (u32)48), 301736U);
	c = (v0 == 0); vf_sw((sp + 40U), v1); if (c) goto L_1fc;
	a1 = 0;
	a1 = a1 + ((u32)(uintptr_t)(tparams_day_storage) + 0U);
L_60:
	v0 = 0;
	a1 = s5 + a1;
	v0 = v0 + ((u32)(uintptr_t)vae_x_tisp_get_tuning + 0U);
	tg = v0; s2 = vae_lw((a1 + (u32)0), 301772U); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301768U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	c = (v0 == 0); s1 = (u32)128; if (c) goto L_94;
	s0 = s0 << 7;
	v0 = v0 + s0;
	a0 = vae_lw((v0 + (u32)216), 301792U);
	c = (a0 == 0);  if (c) goto L_94;
	s1 = vae_lbu((v0 + (u32)220), 301804U);
L_94:
	v0 = s6 + (u32)698;
	vf_sw((sp + 44U), v0);
	v0 = s3 + s5;
	v0 = vae_lw((v0 + (u32)0), 301820U);
	s0 = 0;
	s0 = s0 + ((u32)(uintptr_t)vae_tisp_defog_strength_itp + 0U);
	v0 = vae_lw((v0 + (u32)36), 301832U);
	s4 = 1U << 16;
	s7 = s6 + (u32)707;
	c = (v0 != 0); s8 = s6 + (u32)716; if (c) goto L_208;
	a1 = s4 + (u32)28300;
	a0 = s1;
	a2 = s6 + (u32)680;
	tg = s0; a1 = s2 + a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301864U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s4 + (u32)28309;
	a0 = s1;
	a2 = s6 + (u32)689;
	tg = s0; a1 = s2 + a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301884U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s4 + (u32)28318;
	a0 = s1;
	a2 = s6 + (u32)698;
	tg = s0; a1 = s2 + a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301904U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s4 + (u32)28327;
	a1 = s2 + a1;
	a2 = s7;
	tg = s0; a0 = s1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301924U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s4 + (u32)28336;
L_114:
	a2 = s8;
	a1 = s2 + a1;
	tg = s0; a0 = s1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301944U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	s0 = s6 + (u32)180;
	a2 = (u32)5;
	v0 = v0 + ((u32)(uintptr_t)vae_x_memcpy + 0U);
	a0 = sp + 32U;
	tg = v0; a1 = s0; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 301972U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vae_lbu((s6 + (u32)622), 301980U);
	c = (v0 != 0); ra = vf_lw((sp + 84U)); if (c) goto L_1d0;
	s3 = s3 + s5;
	v0 = vae_lw((s3 + (u32)0), 301996U);
	a2 = s6 + (u32)680;
	a1 = s6 + (u32)644;
	a0 = vae_lw((v0 + (u32)24), 302008U);
	v0 = s6 + (u32)698;
	a3 = s6 + (u32)689;
	vae_sw((s6 + (u32)0), a0, 302020U);
	vf_sw((sp + 16U), v0);
	v0 = 0;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_interp_trans_k + 0U);
	vf_sw((sp + 28U), s0);
	vf_sw((sp + 24U), s8);
	tg = v0; vf_sw((sp + 20U), s7); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 302044U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	a2 = (u32)5;
	a1 = s0;
	v0 = v0 + ((u32)(uintptr_t)vae_dfg_array_cmp + 0U);
	tg = v0; a0 = sp + 32U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 302068U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	c = (v0 != 0); ra = vf_lw((sp + 84U)); if (c) goto L_1d0;
	v0 = vf_lw((sp + 40U));
	v1 = vf_lw((sp + 40U));
	v0 = v0 + (u32)3178;
	v1 = v1 + (u32)3358;
L_1b8:
	a0 = vae_lbu((v0 + (u32)0), 302100U);
	v0 = v0 + (u32)1;
	a0 = a0 & 15U;
	c = (v1 != v0); vae_sb((v0 + (u32)-1), a0, 302116U); if (c) goto L_1b8;
	ra = vf_lw((sp + 84U));
L_1d0:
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
L_1fc:
	a1 = 0;
	c = 1; a1 = a1 + ((u32)(uintptr_t)(tparams_night_storage) + 0U); if (c) goto L_60;
L_208:
	a1 = s4 + (u32)28384;
	a0 = s1;
	a2 = s6 + (u32)680;
	tg = s0; a1 = s2 + a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 302192U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s4 + (u32)28393;
	a0 = s1;
	a2 = s6 + (u32)689;
	tg = s0; a1 = s2 + a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 302212U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s4 + (u32)28402;
	a0 = s1;
	a2 = s6 + (u32)698;
	tg = s0; a1 = s2 + a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 302232U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s4 + (u32)28411;
	a1 = s2 + a1;
	a2 = s7;
	tg = s0; a0 = s1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 302252U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	c = 1; a1 = s4 + (u32)28420; if (c) goto L_114;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_pm_get_regsize (.text+0x44930, 5 insns, frame 0) */
u64 noinline vae_tisp_defog_pm_get_regsize(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[2] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = vae_lw((a1 + (u32)0), 280880U);
	v0 = v0 + (u32)199;
	vae_sw((a1 + (u32)0), v0, 280888U);
	v0 = 0U; return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_pm_suspend (.text+0x44944, 47 insns, frame 40) */
u64 noinline vae_tisp_defog_pm_suspend(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[11] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	vf_sw((sp + 24U), s2);
	s2 = 0;
	vf_sw((sp + 32U), s4);
	vf_sw((sp + 20U), s1);
	vf_sw((sp + 16U), s0);
	vf_sw((sp + 36U), ra);
	vf_sw((sp + 28U), s3);
	s0 = a1;
	s1 = (u32)49152;
	s2 = s2 + ((u32)(uintptr_t)vae_x_system_reg_read + 0U);
	s4 = (u32)49836;
L_30:
	v0 = vae_lw((s0 + (u32)0), 280948U);
	a0 = s1;
	v1 = v0 + (u32)4;
	vae_sw((s0 + (u32)0), v1, 280960U);
	vae_sw((v0 + (u32)0), s1, 280964U);
	s3 = vae_lw((s0 + (u32)0), 280968U);
	s1 = s1 + (u32)4;
	v0 = s3 + (u32)4;
	tg = s2; vae_sw((s0 + (u32)0), v0, 280984U); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 280980U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	c = (s1 != s4); vae_sw((s3 + (u32)0), v0, 280992U); if (c) goto L_30;
	s1 = (u32)49840;
	s4 = (u32)49952;
L_68:
	v0 = vae_lw((s0 + (u32)0), 281004U);
	a0 = s1;
	v1 = v0 + (u32)4;
	vae_sw((s0 + (u32)0), v1, 281016U);
	vae_sw((v0 + (u32)0), s1, 281020U);
	s3 = vae_lw((s0 + (u32)0), 281024U);
	s1 = s1 + (u32)4;
	v0 = s3 + (u32)4;
	tg = s2; vae_sw((s0 + (u32)0), v0, 281040U); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 281036U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	c = (s1 != s4); vae_sw((s3 + (u32)0), v0, 281048U); if (c) goto L_68;
	ra = vf_lw((sp + 36U));
	s4 = vf_lw((sp + 32U));
	s3 = vf_lw((sp + 28U));
	s2 = vf_lw((sp + 24U));
	s1 = vf_lw((sp + 20U));
	s0 = vf_lw((sp + 16U));
	v0 = 0U;
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_pm_resume (.text+0x4795c, 15 insns, frame 24) */
u64 noinline vae_tisp_defog_pm_resume(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[7] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = 0;
	vf_sw((sp + 20U), ra);
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_write_reg_para3 + 0U);
	tg = v0; a0 = 0U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 293228U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	a1 = (u32)1;
	v0 = v0 + ((u32)(uintptr_t)vae_x_system_reg_write + 0U);
	tg = v0; a0 = (u32)49836; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 293248U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	ra = vf_lw((sp + 20U));
	v0 = 0U;
	 return ((u64)v1 << 32) | v0;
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

/* OEM tisp_defog_interp_trans_k (.text+0x45758, 102 insns, frame 0) */
u64 noinline vae_tisp_defog_interp_trans_k(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[2] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	t6 = vd_lw((csp + 16U), 284504U);
	t5 = vd_lw((csp + 20U), 284508U);
	t3 = vd_lw((csp + 24U), 284512U);
	v0 = vd_lw((csp + 28U), 284516U);
	t1 = a1;
	v1 = 0U;
	t4 = (u32)8;
L_1c:
	t0 = vd_lw((t1 + (u32)0), 284532U);
	t2 = a0 < t0;
	c = (t2 == 0);  if (c) goto L_160;
	c = (v1 != 0);  if (c) goto L_60;
	v1 = vd_lbu((a2 + (u32)0), 284556U);
	vd_sb((v0 + (u32)0), v1, 284560U);
	v1 = vd_lbu((a3 + (u32)0), 284564U);
	vd_sb((v0 + (u32)1), v1, 284568U);
	v1 = vd_lbu((t6 + (u32)0), 284572U);
	vd_sb((v0 + (u32)2), v1, 284576U);
	v1 = vd_lbu((t5 + (u32)0), 284580U);
	vd_sb((v0 + (u32)3), v1, 284584U);
	v1 = vd_lbu((t3 + (u32)0), 284588U);
L_58:
	vd_sb((v0 + (u32)4), v1, 284596U); return ((u64)v1 << 32) | v0;
L_60:
	t1 = v1 << 2;
	a1 = a1 + t1;
	t1 = vd_lw((a1 + (u32)-4), 284608U);
	t4 = v1 + (u32)-1;
	t1 = a0 - t1;
	a0 = t0 - a0;
	t0 = a2 + v1;
	a2 = a2 + t4;
	a2 = vd_lbu((a2 + (u32)0), 284632U);
	t0 = vd_lbu((t0 + (u32)0), 284636U);
	a1 = t1 + a0;
	acc = (u64)((s64)(s32)a2 * (s64)(s32)a0);
	t2 = a1 >> 1;
	acc += (u64)((s64)(s32)t0 * (s64)(s32)t1);
	a2 = (u32)acc;
	a2 = a2 + t2;
	acc = vae_divu(a2, a1, 284664U);
	a2 = (u32)acc;
	vd_sb((v0 + (u32)0), a2, 284672U);
	a2 = a3 + v1;
	a3 = a3 + t4;
	a3 = vd_lbu((a3 + (u32)0), 284684U);
	a2 = vd_lbu((a2 + (u32)0), 284688U);
	acc = (u64)((s64)(s32)a3 * (s64)(s32)a0);
	acc += (u64)((s64)(s32)a2 * (s64)(s32)t1);
	a2 = (u32)acc;
	a2 = a2 + t2;
	acc = vae_divu(a2, a1, 284708U);
	a2 = (u32)acc;
	vd_sb((v0 + (u32)1), a2, 284716U);
	a2 = t6 + v1;
	t6 = t6 + t4;
	a3 = vd_lbu((t6 + (u32)0), 284728U);
	a2 = vd_lbu((a2 + (u32)0), 284732U);
	acc = (u64)((s64)(s32)a3 * (s64)(s32)a0);
	acc += (u64)((s64)(s32)a2 * (s64)(s32)t1);
	a2 = (u32)acc;
	a2 = a2 + t2;
	acc = vae_divu(a2, a1, 284752U);
	a2 = (u32)acc;
	vd_sb((v0 + (u32)2), a2, 284760U);
	a2 = t5 + v1;
	t5 = t5 + t4;
	a3 = vd_lbu((t5 + (u32)0), 284772U);
	a2 = vd_lbu((a2 + (u32)0), 284776U);
	v1 = t3 + v1;
	acc = (u64)((s64)(s32)a3 * (s64)(s32)a0);
	t3 = t3 + t4;
	acc += (u64)((s64)(s32)a2 * (s64)(s32)t1);
	a2 = (u32)acc;
	a2 = a2 + t2;
	acc = vae_divu(a2, a1, 284804U);
	a2 = (u32)acc;
	vd_sb((v0 + (u32)3), a2, 284812U);
	a2 = vd_lbu((t3 + (u32)0), 284816U);
	v1 = vd_lbu((v1 + (u32)0), 284820U);
	acc = (u64)((s64)(s32)a2 * (s64)(s32)a0);
	acc += (u64)((s64)(s32)v1 * (s64)(s32)t1);
	a0 = (u32)acc;
	a0 = a0 + t2;
	acc = vae_divu(a0, a1, 284840U);
	a1 = (u32)acc;
	vd_sb((v0 + (u32)4), a1, 284852U); return ((u64)v1 << 32) | v0;
L_160:
	c = (v1 != t4); t1 = t1 + (u32)4; if (c) goto L_190;
	v1 = vd_lbu((a2 + (u32)8), 284864U);
	vd_sb((v0 + (u32)0), v1, 284868U);
	v1 = vd_lbu((a3 + (u32)8), 284872U);
	vd_sb((v0 + (u32)1), v1, 284876U);
	v1 = vd_lbu((t6 + (u32)8), 284880U);
	vd_sb((v0 + (u32)2), v1, 284884U);
	v1 = vd_lbu((t5 + (u32)8), 284888U);
	vd_sb((v0 + (u32)3), v1, 284892U);
	c = 1; v1 = vd_lbu((t3 + (u32)8), 284900U); if (c) goto L_58;
L_190:
	c = 1; v1 = v1 + (u32)1; if (c) goto L_1c;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_update_reg_para2 (.text+0x47998, 233 insns, frame 48) */
u64 noinline vae_tisp_defog_update_reg_para2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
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
	vf_sw((sp + 36U), s5);
	vf_sw((sp + 32U), s4);
	vf_sw((sp + 28U), s3);
	vf_sw((sp + 24U), s2);
	vf_sw((sp + 40U), s6);
	vf_sw((sp + 20U), s1);
	vf_sw((sp + 16U), s0);
	v0 = vd_lw((a0 + (u32)0), 293324U);
	a3 = (u32)128;
	a2 = (u32)127;
	s0 = vd_lw((v0 + (u32)12), 293336U);
	v1 = vd_lw((v0 + (u32)20), 293340U);
	s1 = vd_lw((v0 + (u32)16), 293344U);
	t2 = vd_lbu((s0 + (u32)317), 293348U);
	t3 = vd_lbu((s0 + (u32)335), 293352U);
	t4 = vd_lbu((s0 + (u32)284), 293356U);
	s5 = a3 - t2;
	t1 = v1;
	s3 = (s32)t2 < (s32)65;
	s4 = (s32)t3 < (s32)65;
	a3 = a3 - t3;
	t5 = s0 + (u32)359;
	t6 = s0 + (u32)376;
	t7 = s0 + (u32)393;
	t8 = s0 + (u32)410;
	t9 = s0 + (u32)427;
	ra = s0 + (u32)444;
	a0 = s0 + (u32)285;
	a1 = s0 + (u32)318;
	t0 = s0 + (u32)336;
	s2 = s0 + (u32)335;
L_94:
	c = (s3 == 0); s6 = vd_lbu((a1 + (u32)0), 293424U); if (c) goto L_2ec;
	s6 = (u32)((s32)t2 * (s32)s6);
	s6 = (u32)((s32)s6 >> 6);
L_a4:
	c = (s4 == 0); v0 = vd_lbu((t0 + (u32)0), 293440U); if (c) goto L_300;
	v0 = (u32)((s32)t3 * (s32)v0);
	v0 = (u32)((s32)v0 >> 6);
L_b4:
	v0 = v0 << 7;
	v0 = v0 & 16256U;
	s6 = s6 & 127U;
	v0 = v0 | s6;
	a1 = a1 + (u32)1;
	vd_sw((t1 + (u32)0), v0, 293472U);
	t0 = t0 + (u32)1;
	c = (a1 != s2); t1 = t1 + (u32)4; if (c) goto L_94;
	a2 = 0U;
	a1 = (u32)63;
	t0 = (u32)128;
	t1 = (u32)17;
	a3 = v1 + (u32)116;
L_ec:
	t2 = vd_lbu((s0 + (u32)353), 293508U);
	v0 = t5 + a2;
	t3 = t2 < (u32)65;
	c = (t3 == 0); v0 = vd_lbu((v0 + (u32)0), 293524U); if (c) goto L_314;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
L_108:
	v0 = v0 & 63U;
	vd_sb((a3 + (u32)0), v0, 293540U);
	t2 = vd_lbu((s0 + (u32)354), 293544U);
	v0 = t6 + a2;
	t3 = t2 < (u32)65;
	c = (t3 == 0); v0 = vd_lbu((v0 + (u32)0), 293560U); if (c) goto L_32c;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
L_12c:
	v0 = v0 & 63U;
	vd_sb((a3 + (u32)17), v0, 293576U);
	t2 = vd_lbu((s0 + (u32)355), 293580U);
	v0 = t7 + a2;
	t3 = t2 < (u32)65;
	c = (t3 == 0); v0 = vd_lbu((v0 + (u32)0), 293596U); if (c) goto L_344;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
L_150:
	v0 = v0 & 63U;
	vd_sb((a3 + (u32)34), v0, 293612U);
	t2 = vd_lbu((s0 + (u32)356), 293616U);
	v0 = t8 + a2;
	t3 = t2 < (u32)65;
	c = (t3 == 0); v0 = vd_lbu((v0 + (u32)0), 293632U); if (c) goto L_35c;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
L_174:
	v0 = v0 & 63U;
	vd_sb((a3 + (u32)51), v0, 293648U);
	t2 = vd_lbu((s0 + (u32)357), 293652U);
	v0 = t9 + a2;
	t3 = t2 < (u32)65;
	c = (t3 == 0); v0 = vd_lbu((v0 + (u32)0), 293668U); if (c) goto L_374;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
L_198:
	v0 = v0 & 63U;
	vd_sb((a3 + (u32)68), v0, 293684U);
	t2 = vd_lbu((s0 + (u32)358), 293688U);
	v0 = ra + a2;
	t3 = t2 < (u32)65;
	c = (t3 == 0); v0 = vd_lbu((v0 + (u32)0), 293704U); if (c) goto L_38c;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
L_1bc:
	v0 = v0 & 63U;
	a2 = a2 + (u32)1;
	vd_sb((a3 + (u32)85), v0, 293724U);
	c = (a2 != t1); a3 = a3 + (u32)1; if (c) goto L_ec;
	a2 = a0 + (u32)32;
	a1 = v1 + (u32)84;
L_1d8:
	v0 = vd_lbu((a0 + (u32)0), 293744U);
	a0 = a0 + (u32)1;
	a1 = a1 + (u32)1;
	v0 = (u32)((s32)v0 * (s32)t4);
	v0 = (v0 >> 7) & 0x7fU;
	c = (a2 != a0); vd_sb((a1 + (u32)-1), v0, 293768U); if (c) goto L_1d8;
	v0 = vd_lbu((s0 + (u32)251), 293772U);
	s2 = 0;
	s2 = s2 + ((u32)(uintptr_t)vae_x_memcpy + 0U);
	vd_sb((v1 + (u32)83), v0, 293784U);
	v0 = vd_lbu((s0 + (u32)186), 293788U);
	a0 = s1 + (u32)2381;
	a1 = s0 + (u32)141;
	vd_sb((v1 + (u32)82), v0, 293800U);
	v0 = vd_lbu((s0 + (u32)185), 293804U);
	a2 = (u32)9;
	vd_sb((v1 + (u32)81), v0, 293812U);
	v0 = vd_lbu((s0 + (u32)114), 293816U);
	vd_sb((v1 + (u32)80), v0, 293820U);
	v0 = s0 + (u32)187;
	vd_sw((v1 + (u32)68), v0, 293828U);
	v0 = s0 + (u32)219;
	vd_sw((v1 + (u32)72), v0, 293836U);
	v0 = s0 + (u32)252;
	vd_sw((v1 + (u32)76), v0, 293844U);
	v0 = vd_lbu((s0 + (u32)114), 293848U);
	vd_sb((s1 + (u32)2415), v0, 293852U);
	v0 = vd_lbu((s0 + (u32)115), 293856U);
	vd_sb((s1 + (u32)2416), v0, 293860U);
	v0 = vd_lbu((s0 + (u32)116), 293864U);
	vd_sb((s1 + (u32)2417), v0, 293868U);
	v0 = vd_lbu((s0 + (u32)117), 293872U);
	vd_sb((s1 + (u32)2418), v0, 293876U);
	v0 = vd_lbu((s0 + (u32)118), 293880U);
	vd_sb((s1 + (u32)2419), v0, 293884U);
	v0 = vd_lbu((s0 + (u32)119), 293888U);
	vd_sb((s1 + (u32)2420), v0, 293892U);
	v0 = vd_lbu((s0 + (u32)120), 293896U);
	vd_sb((s1 + (u32)2421), v0, 293900U);
	v0 = vd_lbu((s0 + (u32)121), 293904U);
	vd_sb((s1 + (u32)2422), v0, 293908U);
	v0 = vd_lbu((s0 + (u32)122), 293912U);
	vd_sb((s1 + (u32)2423), v0, 293916U);
	v0 = vd_lbu((s0 + (u32)123), 293920U);
	tg = s2; vd_sb((s1 + (u32)2424), v0, 293928U); { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 293924U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = s1 + (u32)2390;
	a1 = s0 + (u32)150;
	tg = s2; a2 = (u32)25; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 293940U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = s1 + (u32)2364;
	a1 = s0 + (u32)124;
	tg = s2; a2 = (u32)17; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 293956U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = s0 + (u32)175;
	s0 = s0 + (u32)180;
	vd_sw((s1 + (u32)2176), v0, 293972U);
	vd_sw((s1 + (u32)2180), s0, 293976U);
	ra = vf_lw((sp + 44U));
	s6 = vf_lw((sp + 40U));
	s5 = vf_lw((sp + 36U));
	s4 = vf_lw((sp + 32U));
	s3 = vf_lw((sp + 28U));
	s2 = vf_lw((sp + 24U));
	s1 = vf_lw((sp + 20U));
	s0 = vf_lw((sp + 16U));
	 return ((u64)v1 << 32) | v0;
L_2ec:
	s6 = a2 - s6;
	s6 = (u32)((s32)s6 * (s32)s5);
	s6 = (u32)((s32)s6 >> 6);
	c = 1; s6 = a2 - s6; if (c) goto L_a4;
L_300:
	v0 = a2 - v0;
	v0 = (u32)((s32)v0 * (s32)a3);
	v0 = (u32)((s32)v0 >> 6);
	c = 1; v0 = a2 - v0; if (c) goto L_b4;
L_314:
	v0 = a1 - v0;
	t2 = t0 - t2;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
	c = 1; v0 = a1 - v0; if (c) goto L_108;
L_32c:
	v0 = a1 - v0;
	t2 = t0 - t2;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
	c = 1; v0 = a1 - v0; if (c) goto L_12c;
L_344:
	v0 = a1 - v0;
	t2 = t0 - t2;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
	c = 1; v0 = a1 - v0; if (c) goto L_150;
L_35c:
	v0 = a1 - v0;
	t2 = t0 - t2;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
	c = 1; v0 = a1 - v0; if (c) goto L_174;
L_374:
	v0 = a1 - v0;
	t2 = t0 - t2;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
	c = 1; v0 = a1 - v0; if (c) goto L_198;
L_38c:
	v0 = a1 - v0;
	t2 = t0 - t2;
	v0 = (u32)((s32)v0 * (s32)t2);
	v0 = (u32)((s32)v0 >> 6);
	c = 1; v0 = a1 - v0; if (c) goto L_1bc;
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

/* OEM tisp_defog_write_reg_para3 (.text+0x47888, 53 insns, frame 40) */
u64 noinline vae_tisp_defog_write_reg_para3(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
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
	vf_sw((sp + 24U), s1);
	vf_sw((sp + 20U), s0);
	vf_sw((sp + 28U), s2);
	v0 = vd_lw((a0 + (u32)0), 293040U);
	s0 = 0;
	a1 = 0U;
	s2 = vd_lw((v0 + (u32)16), 293052U);
	a0 = (u32)49836;
	s0 = s0 + ((u32)(uintptr_t)vae_x_system_reg_write + 0U);
	tg = s0; s3 = 5U << 16; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 293064U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a0 = s3 + (u32)160;
	a1 = (u32)257;
	s1 = s2 + (u32)2458;
	tg = s0; s3 = s3 + (u32)164; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 293084U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	s2 = s2 + (u32)2638;
L_60:
	v0 = vd_lbu((s1 + (u32)180), 293096U);
	a1 = vd_lbu((s1 + (u32)360), 293100U);
	a0 = s3;
	v0 = v0 << 8;
	a1 = a1 << 16;
	v0 = v0 | a1;
	a1 = vd_lbu((s1 + (u32)0), 293120U);
	s1 = s1 + (u32)1;
	v0 = v0 | a1;
	a1 = vd_lbu((s1 + (u32)539), 293132U);
	a1 = a1 << 24;
	tg = s0; a1 = v0 | a1; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 293140U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	c = (s2 != s1); a0 = 5U << 16; if (c) goto L_60;
	a1 = 179U << 16;
	a1 = a1 + (u32)258;
	tg = s0; a0 = a0 + (u32)160; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 293164U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	ra = vf_lw((sp + 36U));
	s3 = vf_lw((sp + 32U));
	s2 = vf_lw((sp + 28U));
	s1 = vf_lw((sp + 24U));
	t9 = s0;
	s0 = vf_lw((sp + 20U));
	a1 = (u32)1;
	a0 = (u32)49836;
	tg = t9;  return vae_call(tg, a0, a1, a2, a3, csp, 293204U);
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

/* OEM tisp_defog_update_trans_k (.text+0x458f0, 63 insns, frame 64) */
u64 noinline vae_tisp_defog_update_trans_k(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[17] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	vf_sw((sp + 52U), s2);
	s2 = 0;
	a0 = a0 << 2;
	s2 = s2 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	vf_sw((sp + 56U), s3);
	vf_sw((sp + 60U), ra);
	vf_sw((sp + 48U), s1);
	vf_sw((sp + 44U), s0);
	s2 = a0 + s2;
	v0 = vd_lw((s2 + (u32)0), 284952U);
	a2 = (u32)5;
	a0 = sp + 32U;
	s0 = vd_lw((v0 + (u32)12), 284964U);
	s1 = vd_lw((v0 + (u32)16), 284968U);
	v0 = 0;
	s3 = s0 + (u32)180;
	v0 = v0 + ((u32)(uintptr_t)vae_x_memcpy + 0U);
	tg = v0; a1 = s3; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 284984U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = vd_lbu((s0 + (u32)622), 284992U);
	c = (v0 != 0); ra = vf_lw((sp + 60U)); if (c) goto L_e4;
	v0 = vd_lw((s2 + (u32)0), 285004U);
	a0 = vd_lw((v0 + (u32)24), 285008U);
	v0 = vd_lw((s0 + (u32)0), 285012U);
	c = (v0 == a0); a2 = s0 + (u32)680; if (c) goto L_e4;
	v0 = s0 + (u32)716;
	vd_sw((s0 + (u32)0), a0, 285028U);
	vf_sw((sp + 24U), v0);
	v0 = s0 + (u32)707;
	vf_sw((sp + 20U), v0);
	v0 = s0 + (u32)698;
	vf_sw((sp + 16U), v0);
	v0 = 0;
	a1 = s0 + (u32)644;
	v0 = v0 + ((u32)(uintptr_t)vae_tisp_defog_interp_trans_k + 0U);
	vf_sw((sp + 28U), s3);
	tg = v0; a3 = s0 + (u32)689; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285068U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	v0 = 0;
	a2 = (u32)5;
	a1 = s3;
	v0 = v0 + ((u32)(uintptr_t)vae_dfg_array_cmp + 0U);
	tg = v0; a0 = sp + 32U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 285092U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	c = (v0 != 0); ra = vf_lw((sp + 60U)); if (c) goto L_e4;
	v0 = s1 + (u32)3178;
	s1 = s1 + (u32)3358;
L_cc:
	v1 = vd_lbu((v0 + (u32)0), 285116U);
	v0 = v0 + (u32)1;
	v1 = v1 & 15U;
	c = (v0 != s1); vd_sb((v0 + (u32)-1), v1, 285132U); if (c) goto L_cc;
	ra = vf_lw((sp + 60U));
L_e4:
	s3 = vf_lw((sp + 56U));
	s2 = vf_lw((sp + 52U));
	s1 = vf_lw((sp + 48U));
	s0 = vf_lw((sp + 44U));
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_get_data (.text+0x489b4, 26 insns, frame 0) */
u64 noinline vae_tisp_defog_get_data(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[2] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v1 = 0;
	v1 = v1 + ((u32)(uintptr_t)(dfg_bss) + 240U);
	a0 = a0 << 2;
	a0 = a0 + v1;
	v1 = vd_lw((a0 + (u32)0), 297412U);
	v0 = a1 + (u32)8;
	a1 = a1 + (u32)1448;
	a0 = vd_lw((v1 + (u32)16), 297424U);
L_20:
	v1 = vd_lw((v0 + (u32)0), 297428U);
	v0 = v0 + (u32)8;
	a0 = a0 + (u32)4;
	v1 = (v1 >> 0) & 0x1fffffU;
	vd_sw((a0 + (u32)1436), v1, 297444U);
	a2 = vd_lw((v0 + (u32)-4), 297448U);
	v1 = vd_lw((v0 + (u32)-8), 297452U);
	a2 = a2 << 11;
	v1 = v1 >> 21;
	v1 = a2 | v1;
	v1 = (v1 >> 0) & 0x1fffffU;
	vd_sw((a0 + (u32)716), v1, 297472U);
	v1 = vd_lw((v0 + (u32)-4), 297476U);
	v1 = (v1 >> 10) & 0x1fffffU;
	c = (v0 != a1); vd_sw((a0 + (u32)-4), v1, 297488U); if (c) goto L_20;
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM dfg_array_cmp (.text+0x44a00, 14 insns, frame 0) */
u64 noinline vae_dfg_array_cmp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[2] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v0 = a0;
L_4:
	v1 = v0 - a0;
	v1 = (s32)v1 < (s32)a2;
	c = (v1 != 0);  if (c) goto L_1c;
	v0 = (u32)1; return ((u64)v1 << 32) | v0;
L_1c:
	a3 = vd_lb((v0 + (u32)0), 281116U);
	v1 = vd_lb((a1 + (u32)0), 281120U);
	v0 = v0 + (u32)1;
	c = (a3 == v1); a1 = a1 + (u32)1; if (c) goto L_4;
	v0 = 0U; return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM defog_wei_interpcot (.text+0x44e00, 82 insns, frame 296) */
u64 noinline vae_defog_wei_interpcot(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[75] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	vf_sw((sp + 284U), s3);
	vf_sw((sp + 276U), s1);
	s3 = 0;
	s1 = a1;
	vf_sw((sp + 288U), s4);
	vf_sw((sp + 280U), s2);
	a1 = 0U;
	s2 = a2;
	s3 = s3 + ((u32)(uintptr_t)vae_x_memset + 0U);
	a2 = (u32)128;
	s4 = s1 + a0;
	a0 = sp + 144U;
	vf_sw((sp + 292U), ra);
	vf_sw((sp + 272U), s0);
	tg = s3; s0 = a3; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 282172U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a2 = (u32)128;
	a1 = 0U;
	tg = s3; a0 = sp + 16U; { u64 rv = vae_call(tg, a0, a1, a2, a3, sp, 282188U); v0 = (u32)rv; v1 = (u32)(rv >> 32); }
	a1 = s1;
	a2 = s2;
L_5c:
	c = (a1 != s4); v1 = sp + 16U; if (c) goto L_104;
	a3 = s0;
	a0 = 0U;
	t1 = (u32)31;
	t0 = (u32)32;
	v1 = sp + 144U;
L_78:
	a1 = vd_lw((v1 + (u32)0), 282232U);
	c = (a1 == 0); v0 = sp + 16U; if (c) goto L_140;
	a2 = a0 << 2;
	a2 = v0 + a2;
	a2 = vd_lw((a2 + (u32)0), 282252U);
	v0 = a1 >> 1;
	v0 = v0 + a2;
	acc = vae_divu(v0, a1, 282264U);
	v0 = (u32)acc;
	v0 = v0 & 255U;
	a1 = v0 < (u32)32;
	c = (a1 == 0);  if (c) goto L_138;
	vd_sb((a3 + (u32)0), v0, 282288U);
L_b4:
	c = (a0 == 0);  if (c) goto L_d4;
	a1 = vd_lbu((a3 + (u32)-1), 282300U);
	v0 = vd_lbu((a3 + (u32)0), 282304U);
	v0 = v0 < a1;
	c = (v0 == 0);  if (c) goto L_d4;
	vd_sb((a3 + (u32)0), a1, 282320U);
L_d4:
	a0 = a0 + (u32)1;
	a3 = a3 + (u32)1;
	c = (a0 != t0); v1 = v1 + (u32)4; if (c) goto L_78;
	ra = vf_lw((sp + 292U));
	s4 = vf_lw((sp + 288U));
	s3 = vf_lw((sp + 284U));
	s2 = vf_lw((sp + 280U));
	s1 = vf_lw((sp + 276U));
	s0 = vf_lw((sp + 272U));
	 return ((u64)v1 << 32) | v0;
L_104:
	v0 = vd_lbu((a1 + (u32)0), 282372U);
	a0 = vd_lbu((a2 + (u32)0), 282376U);
	v0 = v0 << 2;
	v0 = v1 + v0;
	v1 = vd_lw((v0 + (u32)128), 282388U);
	a2 = a2 + (u32)1;
	a1 = a1 + (u32)1;
	v1 = v1 + (u32)1;
	vd_sw((v0 + (u32)128), v1, 282404U);
	v1 = vd_lw((v0 + (u32)0), 282408U);
	v1 = v1 + a0;
	c = 1; vd_sw((v0 + (u32)0), v1, 282420U); if (c) goto L_5c;
L_138:
	c = 1; vd_sb((a3 + (u32)0), t1, 282428U); if (c) goto L_b4;
L_140:
	c = 1; vd_sb((a3 + (u32)0), 0U, 282436U); if (c) goto L_b4;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_img_filter25 (.text+0x44c90, 92 insns, frame 224) */
u64 noinline vae_tisp_defog_img_filter25(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[57] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v1 = 0U;
	t4 = sp;
	vf_sw((sp + 208U), s5);
	vf_sw((sp + 204U), s4);
	vf_sw((sp + 196U), s2);
	vf_sw((sp + 220U), s8);
	vf_sw((sp + 216U), s7);
	vf_sw((sp + 212U), s6);
	vf_sw((sp + 200U), s3);
	vf_sw((sp + 192U), s1);
	vf_sw((sp + 188U), s0);
	t5 = sp;
	s5 = (u32)9;
	s2 = (u32)18;
	s4 = (u32)17;
L_40:
	v0 = (s32)v1 < (s32)2;
	c = (v0 != 0); t1 = 0U - v1; if (c) goto L_154;
	v0 = (s32)v1 < (s32)8;
	c = (v0 != 0); t1 = (u32)-2; if (c) goto L_154;
	t7 = s5 - v1;
	t1 = (u32)-2;
L_60:
	t8 = v1 + t1;
	t8 = (u32)((s32)t8 * (s32)s2);
	t9 = t1 << 2;
	t9 = t9 + t1;
	v0 = 0U;
L_74:
	a3 = (s32)v0 < (s32)2;
	c = (a3 == 0); a3 = (s32)v0 < (s32)16; if (c) goto L_15c;
	s6 = 0U - v0;
	s1 = (u32)2;
L_88:
	t2 = t8 + v0;
	s0 = a2 + t9;
	t2 = a0 + t2;
	a3 = t1;
	t0 = 0U;
	t6 = 0U;
L_a0:
	t3 = s6;
L_a4:
	s7 = s0 + t3;
	s8 = t2 + t3;
	s7 = vd_lbu((s7 + (u32)12), 281916U);
	s8 = vd_lbu((s8 + (u32)0), 281920U);
	t3 = t3 + (u32)1;
	t0 = t0 + s7;
	s3 = (u32)((s32)s8 * (s32)s7);
	s7 = (s32)s1 < (s32)t3;
	c = (s7 == 0); t6 = s3 + t6; if (c) goto L_a4;
	a3 = a3 + (u32)1;
	t3 = (s32)t7 < (s32)a3;
	s0 = s0 + (u32)5;
	c = (t3 == 0); t2 = t2 + (u32)18; if (c) goto L_a0;
	a3 = t0 >> 1;
	a3 = a3 + t6;
	acc = vae_divu(a3, t0, 281976U);
	t2 = t5 + v0;
	v0 = v0 + (u32)1;
	a3 = (u32)acc;
	c = (v0 != s2); vd_sb((t2 + (u32)0), a3, 281996U); if (c) goto L_74;
	v0 = (u32)10;
	v1 = v1 + (u32)1;
	c = (v1 != v0); t5 = t5 + (u32)18; if (c) goto L_40;
	v0 = a1 + (u32)180;
L_114:
	v1 = vd_lbu((t4 + (u32)0), 282020U);
	a1 = a1 + (u32)1;
	t4 = t4 + (u32)1;
	c = (v0 != a1); vd_sb((a1 + (u32)-1), v1, 282036U); if (c) goto L_114;
	s8 = vf_lw((sp + 220U));
	s7 = vf_lw((sp + 216U));
	s6 = vf_lw((sp + 212U));
	s5 = vf_lw((sp + 208U));
	s4 = vf_lw((sp + 204U));
	s3 = vf_lw((sp + 200U));
	s2 = vf_lw((sp + 196U));
	s1 = vf_lw((sp + 192U));
	s0 = vf_lw((sp + 188U));
	 return ((u64)v1 << 32) | v0;
L_154:
	c = 1; t7 = (u32)2; if (c) goto L_60;
L_15c:
	s6 = (u32)-2;
	c = (a3 != 0); s1 = (u32)2; if (c) goto L_88;
	c = 1; s1 = s4 - v0; if (c) goto L_88;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_img_filter9 (.text+0x44b60, 76 insns, frame 216) */
u64 noinline vae_tisp_defog_img_filter9(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[55] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v1 = 0U;
	t4 = sp;
	vf_sw((sp + 196U), s3);
	vf_sw((sp + 192U), s2);
	vf_sw((sp + 212U), s7);
	vf_sw((sp + 208U), s6);
	vf_sw((sp + 204U), s5);
	vf_sw((sp + 200U), s4);
	vf_sw((sp + 188U), s1);
	vf_sw((sp + 184U), s0);
	t5 = sp;
	s2 = (u32)18;
	s3 = (u32)10;
L_38:
	v0 = 0U < v1;
	t8 = v1 - v0;
	t8 = (u32)((s32)t8 * (s32)s2);
	t3 = v0 << 2;
	t7 = v1 ^ 9U;
	s4 = 0U - v0;
	t3 = v0 - t3;
	t7 = 0U < t7;
	v0 = 0U;
L_5c:
	s0 = 0U < v0;
	s1 = v0 ^ 17U;
	t1 = t8 + v0;
	s0 = 0U - s0;
	s1 = 0U < s1;
	t9 = a2 + t3;
	t1 = a0 + t1;
	a3 = s4;
	t0 = 0U;
	t6 = 0U;
L_84:
	t2 = s0;
L_88:
	s5 = t9 + t2;
	s6 = t1 + t2;
	s5 = vd_lbu((s5 + (u32)4), 281584U);
	s6 = vd_lbu((s6 + (u32)0), 281588U);
	t2 = t2 + (u32)1;
	t0 = t0 + s5;
	s7 = (u32)((s32)s6 * (s32)s5);
	s5 = (s32)s1 < (s32)t2;
	c = (s5 == 0); t6 = s7 + t6; if (c) goto L_88;
	a3 = a3 + (u32)1;
	t2 = (s32)t7 < (s32)a3;
	t9 = t9 + (u32)3;
	c = (t2 == 0); t1 = t1 + (u32)18; if (c) goto L_84;
	a3 = t0 >> 1;
	a3 = a3 + t6;
	acc = vae_divu(a3, t0, 281644U);
	t1 = t5 + v0;
	v0 = v0 + (u32)1;
	a3 = (u32)acc;
	c = (v0 != s2); vd_sb((t1 + (u32)0), a3, 281664U); if (c) goto L_5c;
	v1 = v1 + (u32)1;
	c = (v1 != s3); t5 = t5 + (u32)18; if (c) goto L_38;
	v0 = a1 + (u32)180;
L_f4:
	v1 = vd_lbu((t4 + (u32)0), 281684U);
	a1 = a1 + (u32)1;
	t4 = t4 + (u32)1;
	c = (v0 != a1); vd_sb((a1 + (u32)-1), v1, 281700U); if (c) goto L_f4;
	s7 = vf_lw((sp + 212U));
	s6 = vf_lw((sp + 208U));
	s5 = vf_lw((sp + 204U));
	s4 = vf_lw((sp + 200U));
	s3 = vf_lw((sp + 196U));
	s2 = vf_lw((sp + 192U));
	s1 = vf_lw((sp + 188U));
	s0 = vf_lw((sp + 184U));
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}

/* OEM tisp_defog_max_filter (.text+0x44a38, 74 insns, frame 208) */
u64 noinline vae_tisp_defog_max_filter(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 at = 0, v0 = 0, v1 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0, t5 = 0, t6 = 0, t7 = 0, s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, t8 = 0, t9 = 0, k0 = 0, k1 = 0, gp = 0, s8 = 0, ra = 0;
	u32 tg = 0, c = 0; u64 acc = 0;
	u32 vframe[53] __aligned(8);
	u32 sp = (u32)(uintptr_t)vframe;
	(void)tg; (void)c; (void)acc; (void)sp; (void)csp; (void)at; (void)k0; (void)k1; (void)gp; (void)ra;
	vae_fn_enter();
	v1 = 0U;
	t6 = (u32)18;
	vf_sw((sp + 196U), s2);
	vf_sw((sp + 192U), s1);
	vf_sw((sp + 188U), s0);
	vf_sw((sp + 204U), s4);
	vf_sw((sp + 200U), s3);
	t1 = sp;
	t2 = sp;
	s2 = (u32)9;
	s1 = (u32)17;
	s0 = (u32)10;
L_34:
	c = (v1 == 0);  if (c) goto L_88;
	t7 = (u32)9;
	c = (v1 != s2); t3 = v1 + (u32)-1; if (c) goto L_8c;
L_48:
	s3 = (u32)((s32)t3 * (s32)t6);
	v0 = 0U;
L_50:
	c = (v0 == 0);  if (c) goto L_94;
	t9 = (u32)17;
	c = (v0 != s1); t8 = v0 + (u32)-1; if (c) goto L_98;
L_64:
	a2 = 0U - a0;
	a2 = a2 - s3;
	t4 = t3;
	a3 = 0U;
L_74:
	t0 = (s32)t7 < (s32)t4;
	c = (t0 != 0); t0 = t8 - a2; if (c) goto L_d8;
	c = 1; t5 = t0 + a2; if (c) goto L_c0;
L_88:
	t3 = 0U;
L_8c:
	c = 1; t7 = v1 + (u32)1; if (c) goto L_48;
L_94:
	t8 = 0U;
L_98:
	c = 1; t9 = v0 + (u32)1; if (c) goto L_64;
L_a0:
	t5 = vd_lbu((t0 + (u32)0), 281304U);
	s4 = t5 < a3;
	c = (s4 == 0);  if (c) goto L_b4;
	t5 = a3;
L_b4:
	a3 = t5 & 255U;
	t0 = t0 + (u32)1;
	t5 = t0 + a2;
L_c0:
	t5 = (s32)t9 < (s32)t5;
	c = (t5 == 0);  if (c) goto L_a0;
	t4 = t4 + (u32)1;
	c = 1; a2 = a2 + (u32)-18; if (c) goto L_74;
L_d8:
	a2 = t2 + v0;
	v0 = v0 + (u32)1;
	c = (v0 != t6); vd_sb((a2 + (u32)0), a3, 281372U); if (c) goto L_50;
	v1 = v1 + (u32)1;
	c = (v1 != s0); t2 = t2 + (u32)18; if (c) goto L_34;
	v0 = a1 + (u32)180;
L_f8:
	v1 = vd_lbu((t1 + (u32)0), 281392U);
	a1 = a1 + (u32)1;
	t1 = t1 + (u32)1;
	c = (v0 != a1); vd_sb((a1 + (u32)-1), v1, 281408U); if (c) goto L_f8;
	s4 = vf_lw((sp + 204U));
	s3 = vf_lw((sp + 200U));
	s2 = vf_lw((sp + 196U));
	s1 = vf_lw((sp + 192U));
	s0 = vf_lw((sp + 188U));
	 return ((u64)v1 << 32) | v0;
	return ((u64)v1 << 32) | v0;
}
