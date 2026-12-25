# tx_isp_csi_activate_subdev (t23, openimp #2200 #2198): subdev (clock array +0xbc, clock count +0xc0, CSI device +0xd4) ->
# CSI device (state +0x12c: 1 -> 2 and clks[0..clk_num-1] enabled; mutex +0x130 recorded with its argument).  NULL / ERR_PTR
# subdev, device and clock array pointers are cases of their own (-22 / no clocks).
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 nest:512:0xd4=[st:0x500:0x12c=1,2,3]:0xbc=[buf:32]:0xc0=0,1,2,4
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 nest:512:0xd4=[st:0x500:0x12c=1]:0xbc=0,0xfffff001,0xfffffff4:0xc0=2
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 nest:512:0xd4=0,0xfffff001,0xfffffff4,0xfffff000
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 r:0xfffff000:0xffffffff
tx_isp_csi_activate_subdev tx_isp_csi_activate_subdev v0 r:0:0
CALLS private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1 private_clk_enable:1
KEEPV1
