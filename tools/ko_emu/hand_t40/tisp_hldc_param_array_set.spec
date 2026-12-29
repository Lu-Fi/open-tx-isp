# hand spec (openimp #2613): vendor tisp_hldc_param_array_set (tx-isp-t40.ko b311092b, 0x6b8a4) with its real callees
# tisp_hldc_par_refresh 0x6b63c and tisp_hldc_con_par_cfg 0x6b4e8: the record and every register write in order.  The generated
# spec has no record.  Bytes 28 / 30 (0 is written as 32) take 0 as well.
# Sensor 1 is not covered: ours has no second-sensor init (stock tisp_hldc_sec_init 0x6b774), so sec_hldc_para is always NULL.
# Deliberate differences of ours, not covered here: it holds t40_hldc_lock (mutex_lock / mutex_unlock return 0 unrecorded on ours),
# and without a record it returns -1 where stock writes through NULL (docs/BEYOND_VENDOR.md, tests/t40_lock_order_2120.py).
tisp_hldc_param_array_set tisp_hldc_param_array_set v0 r:0:0 st:32:28=0,0x00010000,0x00000020,0x7fff0001,0xffffffff
CALLS system_reg_write:2
GLOBAL main_hldc_para main_hldc_para 4 p:0:32
