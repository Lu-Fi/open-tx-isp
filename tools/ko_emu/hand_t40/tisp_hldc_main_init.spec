# tisp_hldc_main_init (t40, openimp #1943): the level of the "kmalloc hldc para failed" message is recorded (stock 0x6b6a0 path
# with private_kmalloc() == NULL, the only path a spec without a heap callee reaches).
tisp_hldc_main_init tisp_hldc_main_init v0 
CALLS private_kmalloc:2 tiziano_hldc_params_refresh:1 tisp_hldc_par_refresh:2 isp_printf:1
KEEPV1
GLOBAL main_hldc_para main_hldc_para 4
