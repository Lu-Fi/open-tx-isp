# hand state spec (openimp #539 pf-t21): awb_first 0/1 so the one-time zone-grid writes (0x804..0x824) run
tiziano_awb_set_hardware_param tiziano_awb_set_hardware_param v0
CALLS system_reg_write:2
KEEPV1
GLOBAL awb_first awb_first 4 w:0:0,1
GLOBAL _awb_parameter _awb_parameter 180
