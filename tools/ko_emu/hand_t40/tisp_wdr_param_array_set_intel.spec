# hand spec (openimp #1758): stock tisp_wdr_param_array_set_intel (e48557c2 0x4285c) with allocated tool (2668 bytes) and used
# (13980 bytes) blocks; tool byte 1313 (byte 1 of the word at 1312) switches the ten deghost copies.  All 89
# copies and three words are real, tisp_wdr_direct_reg_refresh is recorded (own proof: tools/ko_emu/oracle_t40_wdr_regs_539.py).  The generated
# spec leaves the block pointers NULL: stock writes through address 0, ours returns -ENODEV (docs/BEYOND_VENDOR.md).  Channel 0
# only: nothing in our driver sets the pointers of the second sensor, the compiler folds that leg to -ENODEV.
tisp_wdr_param_array_set_intel tisp_wdr_param_array_set_intel v0 r:0:0 st:2668:1312=0x00000100,0x00010103,0x00000000,0x00000200,0x0001ff01
CALLS tisp_wdr_direct_reg_refresh:1
GLOBAL deghost_en deghost_en 2
GLOBAL main_wdr_tool_para main_wdr_tool_para 4 p:0:2668
GLOBAL main_wdr_used_para main_wdr_used_para 4 p:0:13980
