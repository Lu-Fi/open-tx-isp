# tx_isp_vin_slake_subdev (t41, openimp #1943): VIN runtime state spec. sensor list head +0x114 (&0x114 = empty), active sensor
# +0x11c, mutex +0x120, state +0x130 (1..4), use count +0x134 (0 / 1 = last user, 2 = still used).  A random use count
# never reached the teardown; the callees are recorded with their {0, 0} argument block and the lock address.
tx_isp_vin_slake_subdev tx_isp_vin_slake_subdev v0 nest:512:0x134=0,1,2:0x130=1,2,3,4:0x11c=0,0x50003000:0x114=&0x114,&16
tx_isp_vin_slake_subdev tx_isp_vin_slake_subdev v0 pbuf:512
CALLS vin_s_stream:2@1:8 tx_isp_vin_init:2@1:8 subdev_sensor_ops_set_input:2@1:8 subdev_sensor_ops_release_all_sensor:1 private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1
KEEPV1
