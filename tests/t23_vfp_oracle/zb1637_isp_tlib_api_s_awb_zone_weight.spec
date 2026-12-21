# openimp #1637: vendor isp_tlib_api_s_awb_zone_weight vs tx-isp-t23.ko 7695c89c (no table -1; mesh to tparams + 0x14a34, day/night banks +0x1934, _awb_wght)
isp_tlib_api_s_awb_zone_weight isp_tlib_api_s_awb_zone_weight v0 u32 buf:900
isp_tlib_api_s_awb_zone_weight isp_tlib_api_s_awb_zone_weight v0 u32 one:0
GLOBAL _awb_wght _awb_wght 900
GLOBAL tparams+0x14a34 tparams+0x14a34 900
GLOBAL tparams_day tparams_day 4 w:0:0x50000000
GLOBAL tparams_night tparams_night 4 w:0:0x50004000
MAP 0x50000000 0x2400
MAP 0x50004000 0x2400
NOP isp_printf
