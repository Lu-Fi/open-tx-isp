# openimp #1637: vendor apical_isp_awb_zone_weight_s_attr.isra.68 vs tx-isp-t23.ko 7695c89c (900-byte user mesh to a stack copy, a failed copy only logged, toolbox setter result returned)
apical_isp_awb_zone_weight_s_attr.isra.68 apical_isp_awb_zone_weight_s_attr_isra_68 v0 u32
CALLS private_copy_from_user:0=0,0,5!0:900
GLOBAL _awb_wght _awb_wght 900
GLOBAL tparams+0x14a34 tparams+0x14a34 900
GLOBAL tparams_day tparams_day 4 w:0:0x50000000
GLOBAL tparams_night tparams_night 4 w:0:0x50004000
MAP 0x50000000 0x2400
MAP 0x50004000 0x2400
NOP isp_printf
