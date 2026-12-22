# hand state spec (openimp #1788): arg1 = VIN device (sensor slot at +4*(idx+71), state word at +4*(idx+78)), arg2 = {enable, idx};
# the sensor core init callback is the fn stub sinit. RET v0: the stock returns int, $v1 is the stale state value (li v1,3 / 2)
tx_isp_vin_init tx_isp_vin_init v0 nest:0x200:284=[nest:0x100:252=[nest:8:0=[nest:8:4=0x70000f00]]] st:8:0=0,1,5:4=0
tx_isp_vin_init tx_isp_vin_init v0 nest:0x200:288=[nest:0x100:252=[nest:8:0=[nest:8:4=0x70000f00]]] st:8:0=0,1:4=1
tx_isp_vin_init tx_isp_vin_init v0 nest:0x200:284=[nest:0x100:252=[nest:8:0=[nest:8:4=0]]] st:8:0=0,1:4=0
tx_isp_vin_init tx_isp_vin_init v0 nest:0x200:284=[nest:0x100:252=[nest:8:0=0]] st:8:0=0,1:4=0
tx_isp_vin_init tx_isp_vin_init v0 nest:0x200:284=0:288=0 st:8:0=0,1:4=0,1
FN sinit
NOP isp_printf
CALLS isp_printf:0 sinit:1=0,-515,-22,5
KEEPV1
