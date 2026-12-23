# sensor_set_mode (T21 stock 0x90dc, openimp #539): g_ispcore is NULL or points at a core block whose notify hook
# (+0x7c) is NULL or a callback; the callback fails or succeeds and may rewrite the mode byte the failure print shows.
# core +0xec / +0xf0 = active size, +0x120 = the sensor state (timing words at +0x68 .. +0x78).  Page 0 is mapped
# because the stock code loads core->sensor in the delay slot of its NULL test.  The format string of the failure
# print is compared as (level, format): the stock call passes the mode byte where the format wants a string and nothing
# for %d, ours passes the function name and the byte (openimp #1803).  The format string is the stock $LC0 at .rodata.str1.4+0x1394 (PTRSYM name $LC0@1394) ("%s %d Failed to ioctl!\n").
# notify:2@2:1 records the mode byte the hook is handed (preset 1), since the print no longer shows it on both sides.
sensor_set_mode sensor_set_mode v0 u32 buf:0xa0
FN notify
CALLS notify:2@2:1=0,0,0,-22,1,0!2:1 isp_printf:2=0,5,-16
PTRSYM $LC0@1394|LC0
GLOBAL g_ispcore g_ispcore 4 w:0:0x30000000,0x30000000,0x30000000,0
MAP 0 0x1000
MAP 0x30000000 0x200 0x7c=0x70000f00,0x70000f00,0x70000f00,0 0xec=1920,0x12345678,0 0xf0=1080,0xfffe1234,1 0x120=0x30001000
MAP 0x30001000 0x100 0x68=0x00050003,0xffff8001,0 0x6c=0x04657fff,0x80010002,0xffff0000 0x74=0x04650898,0x80017fff 0x78=0x00020464,0x0001ffff
