# tisp_g_fcrop_control (t31, openimp #1943): the stock reads ds0_attr words 8..12 (+32 enable, +36 left, +40 top, +44 width, +48 height)
# and tispinfo words 0/1 (stock 0x647d4..0x64830); ours keeps them in data_b2e04..data_b2e14, tispinfo[0..3] and data_b2f34.
# The generated spec had no globals, so the enable == 1 branch and the stored enable byte went unchecked.
tisp_g_fcrop_control tisp_g_fcrop_control v0 out:20
tisp_g_fcrop_control tisp_g_fcrop_control v0 pbuf:512
GLOBAL ds0_attr+32 data_b2e04 4 w:0:0,1,2,0x101
GLOBAL ds0_attr+36 data_b2e08 4
GLOBAL ds0_attr+40 data_b2e0c 4
GLOBAL ds0_attr+44 data_b2e10 4
GLOBAL ds0_attr+48 data_b2e14 4
GLOBAL tispinfo tispinfo 4
GLOBAL tispinfo+4 data_b2f34 4
