tisp_set_sharpness tisp_set_sharpness v0 r:0:0 r:0:255
VEC tisp_set_sharpness 0 0
VEC tisp_set_sharpness 0 128
VEC tisp_set_sharpness 0 255
MAP 0x300000 0x40 0x0=0,0xffffffff,0x12345678 0x4=0,0xffffffff,0x9abcdef0 0x8=0,0xffffffff,0x0badf00d
GLOBAL tisp_tattr tisp_tattr 4 w:0:0x80300000
CALLS tisp_ysp_sharpness_set:2=0,0xffffffea
