# AWB_fsm_switch_state (OEM 0x2ebb8, SDK void): state word ctx[1] and the per-state action; the return value is unused by every caller (openimp #539, tr-t30c)
AWB_fsm_switch_state AWB_fsm_switch_state none st:64:4=0,1,2,3,4,5,6,7,8,9,10,11,12 r:0:13
CALLS awb_init:1 awb_coeffs_write:0=0x11,0x12 awb_calc_avg_weighted_gr_gb:1=0x13 awb_zones_calculate:0=0x14 awb_process_temp_and_shift:0=0x15 awb_update:0=0x16 awb_normalise:1=0x17 AWB_request_interrupt:2=0x18 apical_isp_raise_event:2=0x19 awb_detect_light_source:1=0x1a awb_process_light_source:1=0x1b
KEEPV1
