# tisp_gamma_param_array_get (t21, openimp #1943): table ids 0x2f..0x2f (the window the function checks) instead of a random u32 id, which only
# ever took the "not support" branch; the tables of the switch are seeded and compared (GLOBAL).
tisp_gamma_param_array_get tisp_gamma_param_array_get v0 r:0x2d:0x31 pbuf:512 pbuf:512
tisp_gamma_param_array_get tisp_gamma_param_array_get v0 u32 pbuf:512 pbuf:512
NOP isp_printf
CALLS isp_printf:0
KEEPV1
GLOBAL tiziano_gamma_lut tiziano_gamma_lut 516
