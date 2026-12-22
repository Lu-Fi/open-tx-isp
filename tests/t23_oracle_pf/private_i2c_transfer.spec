# vendor: pfaces table +200; ours: i2c_transfer import. cust_mode only mirrors the pfaces word (ours does not read it)
private_i2c_transfer private_i2c_transfer v0 u32 u32 r:-2:8
GLOBAL pfaces cust_mode 4 w:0:0x00400000
MAP 0x00400000 4096 200=0x70000f00
FN i2c_transfer
CALLS i2c_transfer:3=0,1,2,-5,-110
