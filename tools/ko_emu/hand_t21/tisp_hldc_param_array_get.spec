# tisp_hldc_param_array_get (t21, openimp #1943): table ids 0x185..0x185 (the window the function checks) instead of a random u32 id, which only
# ever took the "not support" branch; the tables of the switch are seeded and compared (GLOBAL).
tisp_hldc_param_array_get tisp_hldc_param_array_get v0 r:0x183:0x187 pbuf:512 pbuf:512
tisp_hldc_param_array_get tisp_hldc_param_array_get v0 u32 pbuf:512 pbuf:512
NOP isp_printf
CALLS isp_printf:0
KEEPV1
GLOBAL hldc_con_par_array hldc_con_par_array 72
