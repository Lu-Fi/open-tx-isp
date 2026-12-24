# tiziano_dmsc_init (t23, openimp #1820): stock ignores the result of tiziano_dmsc_params_refresh, sets the DMSC gain latch
# (unnamed static .data+0x34930) to 0xffffffff, calls tisp_dmsc_par_refresh(0x10000, 0x10000, 1) and returns 0.
# openimp #1923 (fixed): ours forwarded the callee results (stock returns 0); the CALLS line hands out result lists
# (0 / 1 and 0 / 5), so a forwarded result is a mismatch.
tiziano_dmsc_init tiziano_dmsc_init v0
CALLS tiziano_dmsc_params_refresh:0=0,1 tisp_dmsc_par_refresh:3=0,5
GLOBAL .data+0x34930 regtrace_t23_dmsc_gain_old 4
