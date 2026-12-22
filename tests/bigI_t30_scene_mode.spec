# scene_mode (OEM 0x23384): get / set of the scene preset: apical_command sequence, stab manual-gain words,
# preset copy (#463, 9 bytes), scene gain, return value (openimp #539, tr-t30c)
scene_mode scene_mode v0 st:0x1500:0x50=0,1,0x1234,0xffff r:0x3e:0x50 r:0:0 buf:4
scene_mode scene_mode v0 st:0x1500:0x14f8=0x00010000,0xabcd0000 r:0x40:0x40 r:1:3 buf:4
CALLS apical_command:3=0,0,0,0,0,0,-1 _GET_UCHAR_PTR:1=0x00790000
MAP 0x00790000 0x20 0=0x04030201 4=0x08070605 8=0x0a09
GLOBAL stab stab 0x3c
KEEPV1
