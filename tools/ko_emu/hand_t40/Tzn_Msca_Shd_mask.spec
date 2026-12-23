# Tzn_Msca_Shd_mask (t40, vendor 0x6c990, openimp #1852): mask units of 16 bytes from state +0x24; the enable BYTE at
# unit +0x24 decides whether the position word is written.  The word values keep the enable byte 0 with a non-zero
# u16 at +0x26 (the case the 32-bit read of the lift got wrong).  system_reg_read != 0 = "SHD dma is busy".
# RUN-VENDOR Tzn_Msca_Shd_Sta
Tzn_Msca_Shd_mask Tzn_Msca_Shd_mask v0 r:0:3 st:0x800:0x24=0x12340000,1,0,0xabcd0100,0x00010001:0x34=0x12340000,1,0,0xabcd0100:0x44=0x00010000,0x55,0:0x54=0xffff0000,0x80,0
NOP __private_spin_lock_irqsave isp_printf private_spin_unlock_irqrestore
CALLS __private_spin_lock_irqsave:1 system_reg_write:2 system_reg_read:1=0,0,0,0,0,0,0,1
KEEPV1
