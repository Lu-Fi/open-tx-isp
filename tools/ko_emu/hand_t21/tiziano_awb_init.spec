# hand state spec (openimp #539 pf-t21): _awb_parameter word 3 (zone count, writes words 4..) and word 1 (writes words 19..) kept inside the 180-byte block; irq_func_cb not compared (slot 0x12 holds the callback address, different per object)
tiziano_awb_init tiziano_awb_init v0 u32 u32
# RUN-VENDOR system_irq_func_set tisp_event_set_cb
CALLS tiziano_awb_params_refresh:0 tiziano_awb_set_hardware_param:0 JZ_Isp_Awb:0 awb_interrupt_static:0
KEEPV1
GLOBAL tisp_wb_attr tisp_wb_attr 28
GLOBAL awb_first awb_first 4
GLOBAL awb_frz awb_frz 4 w:0:0,0,1
GLOBAL _awb_parameter _awb_parameter 180 w:12:0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,1,2,15 w:4:0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,1,2,26
