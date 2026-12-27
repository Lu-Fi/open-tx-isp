# hand spec (openimp #2039): the generated spec plus the block-end ids on every run.  The stock (tx-isp-t31.ko 0x39430)
# refreshes with its only MDNS key, .data+0x17d10 (loads at 0x39600, 0x3b470 ..): -1 until the first tisp_mdns_par_refresh.
# The key is not listed as a GLOBAL on purpose, so both modules pass their own start value: ours passed a second variable
# that started at 0x10000.  The lists, all ids and random keys: tests/t31_binoracle block mdnspa.
tisp_mdns_param_array_set tisp_mdns_param_array_set v0 u32 pbuf:512 pbuf:512
# RUN-OURS tisp_mdns_param_live
NOP isp_printf
CALLS tisp_mdns_all_reg_refresh:1 tisp_mdns_top_func_refresh:0 tisp_mdns_reg_trigger:0
KEEPV1
GLOBAL mdns_wdr_en mdns_wdr_en 4
VEC tisp_mdns_param_array_set 0x190
VEC tisp_mdns_param_array_set 0x208
VEC tisp_mdns_param_array_set 0x27c
