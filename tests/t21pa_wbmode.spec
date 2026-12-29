tisp_s_wb_mode tisp_s_wb_mode v0 r:0:14 u32 u32
# stock 0x10ba8: attributes .bss+19176 (mode, R gain, B gain), awb_moa .bss+19204; every mode returns 0 and sets
# awb_moa, 10 and up keep the attributes (openimp #1203)
GLOBAL .bss+19176 tisp_wb_attr 28
GLOBAL .bss+19204 awb_moa 4
NOP isp_printf
KEEPV1
VEC tisp_s_wb_mode 0xffffffff 1 2
VEC tisp_s_wb_mode 0x80000000 1 2
