# tx_isp_frame_chan_misc_register (t40, vendor 0x10254, openimp #1853): channel record of 900 bytes, miscdevice at +0
# (minor, name +4, fops +8), registered flag +0x28 (0 here: ours keeps a registered node, T40-QUALITY2), name buffer
# +0x2b8, index +0x2cc.  The stored name pointer must be record + 0x2b8.
tx_isp_frame_chan_misc_register tx_isp_frame_chan_misc_register v0 st:900:0x28=0:0x2cc=0,1,2,3
NOP isp_printf
CALLS sprintf:1 private_misc_register:1 isp_printf:0
PTRSYM fs_channel_ops
KEEPV1
