# hand spec (openimp #2613): vendor tisp_hldc_param_array_get (tx-isp-t40.ko b311092b, 0x6b848).  The generated spec has no record
# (a random word or 0 as the pointer).  Here: sensor 0 with its 32-byte record; the copy and the length word are compared.
# Sensor 1 is not covered: ours has no second-sensor init (stock tisp_hldc_sec_init 0x6b774), so sec_hldc_para is always NULL.
# Deliberate differences of ours, not covered here: it holds t40_hldc_lock (mutex_lock / mutex_unlock return 0 unrecorded on ours),
# and without a record it returns -1 where stock reads through NULL (docs/BEYOND_VENDOR.md, tests/t40_lock_order_2120.py).
tisp_hldc_param_array_get tisp_hldc_param_array_get v0 r:0:0 out:32 out:4
GLOBAL main_hldc_para main_hldc_para 4 p:0:32
