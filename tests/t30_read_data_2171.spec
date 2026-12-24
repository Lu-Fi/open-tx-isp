# read_data (T30 stock 0x1ec70, openimp #2171): bits 7:0 from the 0x204c read (0x1ecd0), bits 15:8 from the third
# 0x2048 read (0x1ecd4 srl 24 / 0x1ece0 sll 8), logical shifts; read values with bit 31 set and mixed bytes.
read_data read_data v0
CALLS APICAL_READ_32:1=0x80000000,0xff00ff00,0x12345678,0xfedcba98,0,0xffffffff,0x7f80017f,0x00ff00ff
