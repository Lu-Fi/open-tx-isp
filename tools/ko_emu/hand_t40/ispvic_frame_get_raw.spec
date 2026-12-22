# hand state spec (openimp #1788): arg1 = VIC device (sensor {w,h} at +276 + 96 * index, MDMA window pointer +232 -> MAP,
# completion +672), arg2 = raw request {buf, .., +12 width, +16 height, +20 bits (u8), +22 index (u16)}. RET v0: the stock
# returns int ($v1 is stale). The auto spec passed random words that landed in the module images (different contents).
ispvic_frame_get_raw ispvic_frame_get_raw v0 nest:0x400:232=0x00740000:276=1920,640:280=1080,360:372=1920,640:376=1080,360 st:24:0=0,0x1000:12=1920,640:16=1080,360:20=8,16,3,0x10008,0x10010
ispvic_frame_get_raw ispvic_frame_get_raw v0 nest:0x400:232=0x00740000:276=1920:280=1080:372=640:376=360 st:24:0=0x1000:12=1920,640:16=1080,360:20=8,16,0x10008,0x10010
MAP 0x00740000 0x20000
# mips_dma_map_ops is an undefined data import (stub page, word 0 = 0): page 0 makes ops->sync_single_for_device NULL on both sides
MAP 0x00000000 0x1000
NOP isp_printf
CALLS isp_printf:0 mips_dma_map_ops:2 private_wait_for_completion_timeout:2=0,1,-512
KEEPV1
GLOBAL vic_mdma_ch0_sub_get_num vic_mdma_ch0_sub_get_num 4
GLOBAL vic_mdma_bypass_onoff vic_mdma_bypass_onoff 4
