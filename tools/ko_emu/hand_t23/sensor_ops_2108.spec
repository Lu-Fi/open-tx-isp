# T23 sensor / slake leftovers (openimp #2108): sync attribute with NULL (stock 0x1604, 0x56c4: the 0x50 bytes at +0xdc cleared),
# VIC slake (0x1a08: state 2 -> 1 under the mutex +0x134), enum input (0x4978: list walk under the mutex +0xe8).
vic_sensor_ops_sync_sensor_attr vic_sensor_ops_sync_sensor_attr v0 r:0x80002000:0x80002000 r:0:0
csi_sensor_ops_sync_sensor_attr csi_sensor_ops_sync_sensor_attr v0 r:0x80003000:0x80003000 r:0:0
tx_isp_vic_slake_subdev tx_isp_vic_slake_subdev v0 nest:512:0xd4=[st:512:0x12c=0,1,2,3,4]
subdev_sensor_ops_enum_input subdev_sensor_ops_enum_input v0 nest:512:0x1f0=[nest:512:0x1c0=[nest:512:228=%220:236=0x00434241,0x44004241,0x44434241,0]:228=^220,*0x1c0+228:236=0x00434241,0x44004241,0x44434241,0]:220=*0x1f0+228,*0x1f0+228,&220 st:64:0=0,1,2,3
subdev_sensor_ops_enum_input subdev_sensor_ops_enum_input v0 buf:512 r:0:0
CALLS private_mutex_lock:1 private_mutex_unlock:1 vic_core_s_stream:2 vic_core_ops_init:2
MAP 0x2000 512 0xd4=0x80003000
MAP 0x3000 512 0xd8=0x1010101 0xdc=0x2020202 0xe0=0x3030303 0xfc=0x4040404 0x110=0x5050505 0x128=0x6060606 0x12c=0x7070707 0x130=0x8080808
NOP isp_printf
KEEPV1
