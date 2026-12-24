# tx_isp_vic_activate_subdev (t41, openimp #1943): subdev -> VIC runtime (+0x10c), state +0x184 (1 = slake -> 2), mutex +0x194
# recorded with its argument; NULL / ERR_PTR subdev and runtime pointers are cases of their own (stock 0x2c70: -22).
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 nest:512:0x10c=[st:1024:0x184=1,2,3]
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 nest:512:0x10c=0,0xfffffff4,0xfffff001
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 r:0xfffff000:0xffffffff
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 r:0:0
CALLS private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1
KEEPV1
