apical_isp_autozoom_s_attr.isra.28 apical_isp_autozoom_s_attr_isra_28 v0 buf:4
tisp_s_draw_block_attr tisp_s_draw_block_attr v0 u32 st:32:0=0,1,2,3,4,8:4=0,1,2,3,4,0xffffffff
ivdc_core_ops_init ivdc_core_ops_init v0 nest:256:212=[st:400:220=0x13300100:368=0,1,2,3] r:0:1 u32
CALLS memset:3 private_copy_from_user:3=0,0,0,0,0,5!0:36:0=0,1,2,3,7 tisp_s_autozoom_control:2@1:100
GLOBAL mscaler mscaler 2316
MAP 0x13300000 0x10000
POLL 0x13300100 1,3
GLOBAL direct_mode t23_ivdc_direct_mode 4
NOP isp_printf
KEEPV1
