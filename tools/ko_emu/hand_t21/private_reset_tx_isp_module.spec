# private_reset_tx_isp_module (T21 stock 0xaa40, openimp #539): the CPM reset word 0xb00000c4 (KSEG1 of 0x100000c4)
# is a 4-byte MAP window, so both sides read the same word and the reset sequence really runs: bit 20 (reset done) set at once = the three stores, never
# set = 500 polls with msleep(2) and -1.  Without the window the word aliases the module image loaded at 0x10000000 (image + 0xc4: other bytes in the
# stock ko than in our object), which gave 2 false mismatches in 300 cases.
private_reset_tx_isp_module private_reset_tx_isp_module v0 r:0:2
CALLS private_msleep|msleep:1
MAP 0x100000c4 4 0=0x00100000,0,0xffffffff,0xffcfffff,0x00300001,0x00400000
