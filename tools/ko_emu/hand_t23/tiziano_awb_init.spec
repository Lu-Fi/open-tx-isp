# hand spec (openimp #2505): vendor tiziano_awb_init (tx-isp-t23.ko, 0x20418).  _awb_parameter word 3 (zones per row, writes words
# 4..) and word 1 (rows, writes words 19..) stay inside the 180-byte block; every callee is trapped and its arguments compared.
tiziano_awb_init tiziano_awb_init v0 u32 u32
CALLS tiziano_awb_params_refresh:0 tiziano_awb_set_hardware_param:0 Tiziano_awb_set_gain:3 tisp_event_set_cb:3 system_irq_func_set:3
PTRSYM _awb_mf_para _wb_static JZ_Isp_Awb awb_interrupt_static
GLOBAL tisp_wb_attr tisp_wb_attr 28
GLOBAL awb_first awb_first 4
GLOBAL awb_frz awb_frz 4 w:0:0,0,1
GLOBAL _AwbPointPos _AwbPointPos 8
GLOBAL _awb_parameter _awb_parameter 180 w:12:0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,1,2,15 w:4:0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,1,2,26
