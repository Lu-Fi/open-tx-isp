# private_reset_tx_isp_module (t41, openimp #1801): CPM SRBC 0xb00000c4 (physical 0x100000c4) is a 4-byte MAP window so both sides read the same word
# (without it the KSEG1 read lands in the module image loaded at 0x10000000: other bytes in the stock ko than in our object).
private_reset_tx_isp_module private_reset_tx_isp_module v0 r:0:2
CALLS private_msleep|msleep:1
MAP 0x100000c4 4 0=0x00100000,0,0xffffffff,0xffcfffff,0x00300001,0x00400000
