# tx_isp_csi_activate_subdev (t30, openimp #2240, stock 0x2e0c): sd NULL / ERR_PTR and dev_priv (+0xd4) NULL / ERR_PTR
# return -EINVAL; mutex at dev_priv+0x128 around the state word +0x124 (1 -> 2 enables the clocks, other states only
# lock/unlock).  The clock array (+0xbc) NULL or ERR_PTR skips the enable loop (0x2eb0 beqz, 0x2eb4 sltiu -4095);
# clk_num (+0xc0) 0,1,2,4 with a real array.
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 nest:512:0xd4=[st:0x500:0x124=1,2,3]:0xbc=[buf:32]:0xc0=0,1,2,4
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 nest:512:0xd4=[st:0x500:0x124=1]:0xbc=0,0xfffff001,0xffffffff:0xc0=1,2
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 nest:512:0xd4=0,0xfffff001
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 r:0:0
CALLS private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1 private_clk_enable|clk_enable:1
KEEPV1
