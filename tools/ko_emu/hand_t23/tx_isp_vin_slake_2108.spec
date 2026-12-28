# tx_isp_vin_slake_subdev (t23, openimp #2108, stock 0x4798): VIN +0xe4 active sensor, +0xf4 state, +0xf8 count, +0xdc sensor list
tx_isp_vin_slake_subdev tx_isp_vin_slake_subdev v0 nest:512:0xe4=0,0x80001234:0xf4=1,2,3,4:0xf8=0,1,2:0xdc=&0xdc:0xe0=&0xdc
tx_isp_vin_slake_subdev tx_isp_vin_slake_subdev v0 nest:512:0xe4=0,0x80001234:0xf4=1,2,3,4:0xf8=0,1,2:0xdc=0x80005678
CALLS tx_isp_vin_init:2 vin_s_stream:2 subdev_sensor_ops_set_input:1@1:4 subdev_sensor_ops_release_all_sensor:1 private_mutex_lock:1 private_mutex_unlock:1
KEEPV1
