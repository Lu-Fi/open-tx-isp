# hand state spec (openimp #539 pf-t21): g_ispcore -> core, core+288 -> sensor; v0 = core->fps (delay slot lw v0,300(v1) @0x90c8), v1 = core
sensor_fps_control sensor_fps_control v0v1 u32 buf:64
GLOBAL g_ispcore g_ispcore 4 q:0:512:@288=256
