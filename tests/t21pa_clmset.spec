tisp_clm_param_array_set tisp_clm_param_array_set v0 r:0x151:0x153 buf:4200
# the accepted ids; refused ids: tools/ko_emu/oracle_t21_param_refuse.py
CALLS tiziano_set_parameter_clm:0
NOP isp_printf
KEEPV1
VEC tisp_clm_param_array_set 0x151
VEC tisp_clm_param_array_set 0x152
VEC tisp_clm_param_array_set 0x153
GLOBAL tiziano_clm_h_lut tiziano_clm_h_lut 4200
GLOBAL tiziano_clm_s_lut tiziano_clm_s_lut 4200
GLOBAL tiziano_clm_lut_shift tiziano_clm_lut_shift 4
