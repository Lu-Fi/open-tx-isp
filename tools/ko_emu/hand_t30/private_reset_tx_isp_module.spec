# private_reset_tx_isp_module (T30 stock 0x1a9fc, openimp #1801): ctx 0..3 -> CPM word 0xb00000c4 (ctx 0) / 0xb00000ac (ctx 1..3), stop bit,
# poll for the ack bit 500 times with msleep(2), then the two-step release.  The vendor gets the word address from the table CSWTCH.171.
# Both CPM words are 4-byte MAP windows (physical 0x100000c4 / 0x100000ac): without them the KSEG1 read lands in the module image loaded at
# 0x10000000 (other bytes in the stock ko than in our object).  Ack bits: ctx0 bit 20, ctx1 bit 6, ctx2 bit 0, ctx3 bit 3.
private_reset_tx_isp_module private_reset_tx_isp_module v0 r:0:2
CALLS private_msleep|msleep:1
MAP 0x100000c4 4 0=0x00100000,0,0xffffffff,0xffefffff,0x00500000,0x00400000
MAP 0x100000ac 4 0=0x40,0x08,0x01,0x48,0,0xffffffff,0xffffff00,0x00000100,0x01
