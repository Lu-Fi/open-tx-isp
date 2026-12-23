# tx_isp_csi_activate_subdev (t40, vendor 0x914c, openimp #1855): subdev +268 = CSI device (states +564 / +568 step
# 1 -> 2 under the spinlock at +592), +244 = clock handle array, +248 = its count: clks[0 .. n-1] are enabled.
# The vendor's unlock of the never-locked mutex at +576 is not compared (ours leaves it out, docs/BEYOND_VENDOR.md).
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 nest:512:268=[st:1024:564=0,1,2,3:568=0,1,2,3]:244=[buf:64]:248=0,1,2,3,5
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 nest:512:268=[st:1024:564=0,1,2:568=0,1,2]:244=0,0xfffff001,0xffffffff:248=0,3
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 st:512:268=0,0xfffff001,0xffffffff
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 r:-4095:0
NOP __private_spin_lock_irqsave private_mutex_unlock private_spin_unlock_irqrestore
CALLS __private_spin_lock_irqsave:1 private_spin_unlock_irqrestore:2 private_clk_prepare_enable:1
KEEPV1
