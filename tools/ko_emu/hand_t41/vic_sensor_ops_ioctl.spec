# vic_sensor_ops_ioctl (t41, openimp #1943): subdev -> VIC runtime (+0x10c; register base pointer +0xe8, bypass word +0x178),
# cmd 0x0200000c..0x02000019 (stock jump table 0x2d48: 14 entries) and arg = {word, vinum 0}; tx_isp_vic_start is recorded.
# NULL / ERR_PTR subdev and runtime are cases of their own.  A NULL arg is not fed (ours returns -EINVAL, the stock reads it).
# Random u32 pointers (generated spec) read the module image: ALIAS-MMIO, nothing compared.
vic_sensor_ops_ioctl vic_sensor_ops_ioctl v0 nest:512:0x10c=[nest:1024:0xe8=[buf:64]] r:0x0200000b:0x0200001a st:16:4=0
vic_sensor_ops_ioctl vic_sensor_ops_ioctl v0 nest:512:0x10c=[nest:1024:0xe8=[buf:64]] r:0x0200000c:0x0200000f st:16:4=0
vic_sensor_ops_ioctl vic_sensor_ops_ioctl v0 nest:512:0x10c=[nest:1024:0xe8=[buf:64]] r:0x02000013:0x02000013 st:16:4=0
vic_sensor_ops_ioctl vic_sensor_ops_ioctl v0 nest:512:0x10c=[nest:1024:0xe8=[buf:64]] r:0x02000019:0x02000019 buf:16
vic_sensor_ops_ioctl vic_sensor_ops_ioctl v0 nest:512:0x10c=0,0xfffffff4,0xfffff001 r:0x0200000c:0x0200000f st:16:4=0
vic_sensor_ops_ioctl vic_sensor_ops_ioctl v0 r:0xfffff000:0xffffffff r:0x0200000c:0x0200000f st:16:4=0
vic_sensor_ops_ioctl vic_sensor_ops_ioctl v0 r:0:0 r:0x0200000c:0x0200000f st:16:4=0
CALLS tx_isp_vic_start:2=0,-22,5
KEEPV1
