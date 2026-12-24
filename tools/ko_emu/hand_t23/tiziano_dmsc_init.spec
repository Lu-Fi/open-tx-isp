# tiziano_dmsc_init (t23, openimp #1820): stock ignores the result of tiziano_dmsc_params_refresh, sets the DMSC gain latch
# (unnamed static .data+0x34930) to 0xffffffff, calls tisp_dmsc_par_refresh(0x10000, 0x10000, 1) and returns 0.
# openimp #1923: ours still forwards the callee results (stock returns 0); with the fix the CALLS line gets result lists
# (tiziano_dmsc_params_refresh:0=0,1 tisp_dmsc_par_refresh:3=0,5).  Callees return 0 here, as they do in both drivers.
tiziano_dmsc_init tiziano_dmsc_init v0
CALLS tiziano_dmsc_params_refresh:0 tisp_dmsc_par_refresh:3
GLOBAL .data+0x34930 regtrace_t23_dmsc_gain_old 4
