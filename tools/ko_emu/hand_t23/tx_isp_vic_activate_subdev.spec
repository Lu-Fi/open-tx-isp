# tx_isp_vic_activate_subdev (t23, openimp #1943): subdev -> VIC device (+0xd4), state +0x12c (1 -> 2), mutex +0x134 recorded
# with its argument; NULL / ERR_PTR subdev and device pointers are cases of their own (-22).
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 nest:512:0xd4=[st:1024:0x12c=1,2,3]
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 nest:512:0xd4=0,0xfffffff4,0xfffff001,0xfffff000
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 r:0xfffff000:0xffffffff
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 r:0:0
CALLS private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1
KEEPV1
