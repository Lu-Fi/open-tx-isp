# tx_isp_vic_activate_subdev (t40, vendor 0x1b00, openimp #1850): the subdev points at the VIC device (+268) whose three
# run states (+612/+616/+620) step 1 -> 2 under the mutex at +644; a NULL / IS_ERR subdev or device returns -EINVAL.
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 nest:512:268=[st:1024:612=0,1,2,3:616=0,1,2,3:620=0,1,2,3]
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 st:512:268=0,0xfffff001,0xffffffff,0xfffffffe
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 r:-4095:0
CALLS private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1
