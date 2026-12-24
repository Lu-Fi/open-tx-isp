# tisp_clm_param_array_set (t21, openimp #1943): table ids 0x151..0x151 (the window the function checks) instead of a random u32 id, which only
# ever took the "not support" branch; the tables of the switch are seeded and compared (GLOBAL).
tisp_clm_param_array_set tisp_clm_param_array_set v0 r:0x14f:0x153 buf:2048
tisp_clm_param_array_set tisp_clm_param_array_set v0 u32 buf:2048
NOP isp_printf
CALLS tiziano_set_parameter_clm:0 isp_printf:0
KEEPV1
GLOBAL tiziano_clm_s_lut tiziano_clm_s_lut 4096
GLOBAL tiziano_clm_lut_shift tiziano_clm_lut_shift 4
GLOBAL tiziano_clm_h_lut tiziano_clm_h_lut 4096
