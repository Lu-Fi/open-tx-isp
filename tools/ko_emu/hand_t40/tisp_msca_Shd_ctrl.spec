# tisp_msca_Shd_ctrl (t40, openimp #1943): shadow mode 0..3 (0 osd, 1 mask, 2 line, else message) and bank 0/1 instead of
# random u32 (which only took the default branch); line_switch 0/1/2 so the toggle and the third line_chx argument are seen;
# the level of the "invalid shadow mode" message is recorded.
tisp_msca_Shd_ctrl tisp_msca_Shd_ctrl v0 r:0:2 r:0:3
tisp_msca_Shd_ctrl tisp_msca_Shd_ctrl v0 r:0:0x101 r:0:3
tisp_msca_Shd_ctrl tisp_msca_Shd_ctrl v0 u32 u32
CALLS Tzn_Msca_Shd_osd:2 Tzn_Msca_Shd_mask:2 Tzn_Msca_Shd_line_chx:3 isp_printf:1
KEEPV1
PTRSYM mscaler_s0 mscaler_s1
GLOBAL mscaler_s0 mscaler_s0 1860
GLOBAL mscaler_s1 mscaler_s1 1860
GLOBAL line_switch line_switch 1
