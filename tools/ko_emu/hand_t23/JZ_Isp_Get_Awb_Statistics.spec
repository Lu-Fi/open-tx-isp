# hand spec (openimp #2505): vendor JZ_Isp_Get_Awb_Statistics (tx-isp-t23.ko, 0x1e2ec).  The second argument packs the zones per
# row (bits 31..28) and the rows (bits 15..12): 15 x 15 four-word records at most.  The frame counter wraps to 0 at 50.
JZ_Isp_Get_Awb_Statistics JZ_Isp_Get_Awb_Statistics v0 buf:3600 u32
JZ_Isp_Get_Awb_Statistics JZ_Isp_Get_Awb_Statistics v0 buf:3600 r:0xf000f000:0xf000ffff
GLOBAL awb_array_r awb_array_r 900
GLOBAL awb_array_g awb_array_g 900
GLOBAL awb_array_b awb_array_b 900
GLOBAL awb_array_ir awb_array_ir 900
GLOBAL awb_array_p awb_array_p 900
GLOBAL awb_num awb_num 2 w:0:0,1,48,49,49,49,50,0xffff
