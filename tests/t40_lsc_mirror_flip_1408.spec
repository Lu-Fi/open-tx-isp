tisp_lsc_mirror_flip tisp_lsc_hvflip v0 r:0:0 r:0:640 r:0:640 r:0:1 r:0:1
# RUN-VENDOR private_vmalloc private_vfree
SETO regtrace_enable_lsc_lit 1
GLOBAL lsc_main_tool_para lsc_lit_banks 4 q:0:41764:b4=16,32,64,80:b5=0:b6=16,24,32,48:b7=0
GLOBAL lsc_wdr_en lsc_lit_banks+20 4 w:0:1
GLOBAL lsc_ct lsc_lit_banks+16 2
GLOBAL lsc_flip_en lsc_lit_flip_en 4 w:0:0,1,256,257
GLOBAL lsc_mirror_en lsc_lit_mirror_en 4 w:0:0,1,256,257
CALLS system_reg_read:1=0,0,0,2 tisp_lsc_lut_valid_judge|lsc_lit_valid_judge:4=1,1,1,-1 tisp_lsc_tool_to_awdr|lsc_lit_refresh_nodes:0 tisp_lsc_interp_by_ct|lsc_lit_interp_by_ct:1 tisp_lsc_interp_by_gain|lsc_lit_interp_by_gain:1 tisp_lsc_write_reg|lsc_lit_write_reg:1 tisp_lsc_prepare_write_lut|lsc_lit_real_write_lut:1 isp_printf:1 vmalloc:1=alloc vfree:1
