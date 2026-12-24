# csi_sensor_ops_ioctl (t41, openimp #1943): sd and arg are kernel (KSEG0) addresses served by MAP windows (ours refuses
# pointers outside the kernel range, the stock only NULL / ERR_PTR: 0x7d6c); cmd around 0x0200000c; csi_phy_start is recorded
# with the vinum word arg + 4.  Random u32 pointers never passed the pointer checks.
csi_sensor_ops_ioctl csi_sensor_ops_ioctl v0 r:0x80001000:0x80001000 r:0x0200000b:0x0200000d r:0x80002000:0x80002000
csi_sensor_ops_ioctl csi_sensor_ops_ioctl v0 r:0xfffff001:0xffffffff r:0x0200000c:0x0200000c r:0x80002000:0x80002000
csi_sensor_ops_ioctl csi_sensor_ops_ioctl v0 r:0:0 r:0x0200000c:0x0200000c r:0x80002000:0x80002000
CALLS csi_phy_start:2
KEEPV1
MAP 0x1000 0x200
MAP 0x2000 16 4=0,1,2,0x10
