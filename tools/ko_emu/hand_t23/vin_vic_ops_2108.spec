# T23 sub-device table bodies (openimp #2108): sd +0xc4 = ops {core, video, pad, sensor}; VIN +0xe4 active sensor, +0xe8 mutex,
# +0xdc sensor list, +0xf4 state, +0xf8 count.  FN addresses: cbinit f00, cbrel f10, cbreset f20, cbsync f30.
vic_core_ops_ioctl vic_core_ops_ioctl v0 nest:512:0xc4=[nest:0x14:0=[st:0x20:4=0,0x70000f00]:12=[st:0x20:4=0,0x70000f30]] r:0x1000000:0x1000002 buf:4
vic_core_ops_ioctl vic_core_ops_ioctl v0 nest:512:0xc4=[nest:0x14:0=0:12=0] r:0x1000000:0x1000001 buf:4
tx_isp_vin_init tx_isp_vin_init v0 nest:512:0xe4=[nest:512:0xc4=[nest:0x14:0=[st:0x20:4=0,0x70000f00,0x70000f00]]] r:0:1
tx_isp_vin_init tx_isp_vin_init v0 nest:512:0xe4=0 r:0:1
tx_isp_vin_reset tx_isp_vin_reset v0 nest:512:0xe4=[nest:512:0xc4=[nest:0x14:0=[st:0x20:8=0,0x70000f20,0x70000f20]]] u32
tx_isp_vin_reset tx_isp_vin_reset v0 nest:512:0xe4=0 u32
tx_isp_vin_activate_subdev tx_isp_vin_activate_subdev v0 st:512:0xf4=0,1,2,3
ispcore_sensor_ops_release_all_sensor ispcore_sensor_ops_release_all_sensor v0 nest:512:0x38=[nest:512:0xc4=[nest:0x14:0xc=[st:8:0=0,0x70000f10,0x70000f10]]]:0x3c=[nest:512:0xc4=[nest:0x14:0xc=[st:8:0=0,0x70000f10,0x70000f10]]]:0x40=0:0x44=0:0x48=0:0x4c=0:0x50=0:0x54=0:0x58=0:0x5c=0:0x60=0:0x64=0:0x68=0:0x6c=0:0x70=0:0x74=[nest:512:0xc4=[nest:0x14:0xc=[st:8:0=0,0x70000f10,0x70000f10]]]
ispvic_frame_channel_clearbuf ispvic_frame_channel_clearbuf v0 nest:512:0xd4=[nest:0x240:0x1f8=&0x1f8:0x1fc=&0x1f8]
FN cbinit cbrel cbreset cbsync
CALLS cbinit:2=0,0xfffffdfd,5 cbrel:1=0,0xfffffdfd,0,7 cbreset:2=0,0xfffffdfd,5 cbsync:2=0,0xfffffdfd,5 tx_isp_subdev_pipo:2 isp_printf:1 private_mutex_lock:1 private_mutex_unlock:1 __private_spin_lock_irqsave:1 private_spin_unlock_irqrestore:1
KEEPV1
