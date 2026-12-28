# hand spec (openimp #2127): vendor tisp_ae_main_deinit (tx-isp-t40.ko b311092b, 0x223c8 / ghidra 0x32de8) and ours.  The same
# kfree / vfree calls with the same arguments and the same cleared AE pointers.  The one deliberate difference: ours also clears
# fliker_info / fliker_para after the free (c:0: ours 0, the vendor keeps the freed pointer); the open driver keeps both tables
# over sessions and tests them for 0 (docs/BEYOND_VENDOR.md, check_t40_unload_2127.sh).
tisp_ae_main_deinit tisp_ae_main_deinit v0 
# RUN-OURS tisp_event_set_cb
CALLS private_kfree:1 private_vfree:0
KEEPV1
GLOBAL fliker_info fliker_info 4 c:0
GLOBAL fliker_para fliker_para 4 c:0
GLOBAL stMainAeInter stMainAeInter 4 w:0:0,0x1000
GLOBAL stMainAeOuter stMainAeOuter 4 w:0:0,0x2000
GLOBAL aeShowPar aeShowPar_storage 4 w:0:0,0x3000
