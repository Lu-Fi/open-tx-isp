# selftest_sensor_id (T30 stock 0x1f70c, openimp #2059): 0x1f724 lw v0,208(a0); 0x1f728 a0 += 52; 0x1f734 jalr v0;
# 0x1f73c sw v0 to *result.  Direction 0..2.
selftest_sensor_id selftest_sensor_id v0 st:0x100:208=0x70000f00 u32 r:0:2 out:4
FN getid
CALLS getid:1=0x1234,0xabcd,0xffff
