# tx_isp_vic_slake_subdev (t41, openimp #1943): subdev -> VIC runtime (+0x10c), state +0x184 (4 streaming: stream off, 3 init:
# deinit, 2 -> 1 under the mutex +0x194).  The callees are recorded with the {0, 0} argument block and the lock address.
tx_isp_vic_slake_subdev tx_isp_vic_slake_subdev v0 nest:512:0x10c=[st:1024:0x184=1,2,3,4,5]
tx_isp_vic_slake_subdev tx_isp_vic_slake_subdev v0 nest:512:0x10c=0,0xfffffff4,0xfffff001
tx_isp_vic_slake_subdev tx_isp_vic_slake_subdev v0 r:0xfffff000:0xffffffff
tx_isp_vic_slake_subdev tx_isp_vic_slake_subdev v0 r:0:0
CALLS vic_core_s_stream:2@1:8 vic_core_ops_init:2@1:8 private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1
KEEPV1
