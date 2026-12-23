# subdev_sensor_ops_enum_input (t40, vendor 0x7724, openimp #1851): VIN list head at +276 with none, one or two sensor
# objects (list node +288, index +280, type +284, name +296 .. +327, u16 interface +380), input mode at +328, mutex
# at +296.  Names with a NUL inside non-zero words and interface words with non-zero upper bytes are the cases the
# lift got wrong (word reads in the name copy, u32 read of the interface).
subdev_sensor_ops_enum_input subdev_sensor_ops_enum_input v0 nest:512:0x1f0=[nest:512:0x1c0=[nest:512:288=%276:296=0x00434241,0x44004241,0x44434241,0:380=0,1,2,0x10001,0x7f0000]:288=^276,*0x1c0+288:296=0x00434241,0x44004241,0x44434241,0:300=0,0x45464748:380=0,1,2,0x10000,0x10001]:276=*0x1f0+288,*0x1f0+288,*0x1f0+288,&276:328=0,1,1 st:40:0=0,1,2,3
subdev_sensor_ops_enum_input subdev_sensor_ops_enum_input v0 r:0:0 buf:40
subdev_sensor_ops_enum_input subdev_sensor_ops_enum_input v0 buf:512 r:0:0
CALLS private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1
