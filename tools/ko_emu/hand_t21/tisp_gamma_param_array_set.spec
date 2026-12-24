# tisp_gamma_param_array_set (t21, openimp #1943): table ids 0x2f..0x2f (the window the function checks) instead of a random u32 id, which only
# ever took the "not support" branch; the tables of the switch are seeded and compared (GLOBAL).
tisp_gamma_param_array_set tisp_gamma_param_array_set v0 r:0x2d:0x31 buf:2048
tisp_gamma_param_array_set tisp_gamma_param_array_set v0 u32 buf:2048
NOP isp_printf
CALLS tiziano_gamma_lut_parameter:0 isp_printf:0
KEEPV1
GLOBAL tiziano_gamma_lut tiziano_gamma_lut 516
