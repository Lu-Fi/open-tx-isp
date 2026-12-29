# hand spec (openimp #2613): vendor tisp_hldc_main_init (tx-isp-t40.ko b311092b, 0x6b6a0) with its real callees
# tiziano_hldc_params_refresh 0x6b5f0 (32 bytes of the bin at tparamsN[0] + 0x18654), tisp_hldc_par_refresh 0x6b63c and
# tisp_hldc_con_par_cfg 0x6b4e8: the kmalloc, its message (level only: the texts lie at other addresses), the record, the pointer and every register write in order.  The
# generated spec has no bin.  private_kmalloc gives the window 0x80300000 (old bytes in it) or 0 = no memory.
# The pointer starts as 0: the only caller path runs tisp_hldc_main_deinit first.  Deliberate differences of ours, not covered:
# without memory stock stores the 0 and ours leaves the 0 of the deinit; the filled record is published under t40_hldc_lock
# (mutex_lock / mutex_unlock return 0 unrecorded on ours), stock publishes it empty (tests/t40_lock_order_2120.py).
tisp_hldc_main_init tisp_hldc_main_init v0
CALLS private_kmalloc:2=0x80300000,0x80300000,0 isp_printf:1 system_reg_write:2
MAP 0x300000 0x20 0x0=0xdeadbeef 0x18=0xdeadbeef 0x1c=0xdeadbeef
MAP 0x200000 0x19000 0x18654=0x1,0x12345678 0x18658=0x2,0x9abcdef0 0x1865c=0x3,0xffffffff 0x18660=0x00050004,0xfffe8001 0x18664=0x00070006,0x7fff0000 0x18668=0x8,0x55aa55aa 0x1866c=0x9,0xaa55aa55 0x18670=0x0,0x00010000,0x00000020,0xffff7fff
GLOBAL main_hldc_para main_hldc_para 4 w:0:0
GLOBAL tparamsN tparamsN 4 w:0:0x80200000
