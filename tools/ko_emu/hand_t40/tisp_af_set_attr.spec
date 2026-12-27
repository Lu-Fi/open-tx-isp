# hand spec (openimp #2505): vendor tisp_af_set_attr (tx-isp-t40.ko b311092b, 0x2f2e4) with its real callees
# (tisp_af_set_attr_refresh 0x2ee10, tisp_af_set_hardware_param 0x2d730, system_reg_write_af 0x2d6ac): every register write
# is compared.  The generated spec passes a random word as the attribute pointer and has no AF context.  Vendor context: the
# pointer table pst*AfOri (words +24 / +32 = the flag bytes +5 / +6 of st*AfInterOri, the rest into the outer block, set A at
# +0x50 as tisp_af_params_transmit fills it); the outer block (a heap block in stock) lies in the AWB defaults, which this
# path never touches.  Ours: t40_af_hw0 / t40_af_hw1 = outer block, active set 0x50 and "init ran" in the word +0x54c.
# Set B (outer +0x122) and the not initialised context: tests/t40_af_hw_host.sh, tools/ko_emu/oracle_t40_af_hw_1212.py.
tisp_af_set_attr tisp_af_set_attr v0 r:0:1 buf:76
tisp_af_set_attr tisp_af_set_attr v0 u32 buf:76
CALLS system_reg_write:2
VPTR pstMainAfOri 24=stMainAfInterOri+5 32=stMainAfInterOri+6 0=stMainAwbInterOri 76=stMainAwbInterOri+0x50 80=stMainAwbInterOri+0x66 84=stMainAwbInterOri+0x70 88=stMainAwbInterOri+0x80 92=stMainAwbInterOri+0x88 96=stMainAwbInterOri+0x90 100=stMainAwbInterOri+0x9a 104=stMainAwbInterOri+0xaa 108=stMainAwbInterOri+0xb2 112=stMainAwbInterOri+0xba 116=stMainAwbInterOri+0xce 120=stMainAwbInterOri+0xde 124=stMainAwbInterOri+0xe6 128=stMainAwbInterOri+0xee 132=stMainAwbInterOri+0x102 136=stMainAwbInterOri+0x112 140=stMainAwbInterOri+0x11a 148=stMainAwbInterOri+0x326
GLOBAL stMainAwbInterOri t40_af_hw0 0x550 w:0x54c:0x00010050
GLOBAL stMainAfInterOri t40_af_inter_ori 5420 w:4:0x00000000,0x01010100,0x00010000,0x00ff0000
GLOBAL af_main_attr t40_af_attr 76
VPTR pstSecAfOri 24=stSecAfInterOri+5 32=stSecAfInterOri+6 0=stSecAwbInterOri 76=stSecAwbInterOri+0x50 80=stSecAwbInterOri+0x66 84=stSecAwbInterOri+0x70 88=stSecAwbInterOri+0x80 92=stSecAwbInterOri+0x88 96=stSecAwbInterOri+0x90 100=stSecAwbInterOri+0x9a 104=stSecAwbInterOri+0xaa 108=stSecAwbInterOri+0xb2 112=stSecAwbInterOri+0xba 116=stSecAwbInterOri+0xce 120=stSecAwbInterOri+0xde 124=stSecAwbInterOri+0xe6 128=stSecAwbInterOri+0xee 132=stSecAwbInterOri+0x102 136=stSecAwbInterOri+0x112 140=stSecAwbInterOri+0x11a 148=stSecAwbInterOri+0x326
GLOBAL stSecAwbInterOri t40_af_hw1 0x550 w:0x54c:0x00010050
GLOBAL stSecAfInterOri t40_af_inter_ori+5420 5420 w:4:0x00000000,0x01010100,0x00010000,0x00ff0000
GLOBAL af_sec_attr t40_af_attr+76 76
