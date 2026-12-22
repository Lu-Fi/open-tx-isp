tisp_channel_start tisp_channel_start v0 r:0:2
# channels 0..2 (msca 3 x 56); mscaler +0x900.. (OSD/mask enable words) left out: ours re-marks them on ch0 (t23_osd_restart, own design)
CALLS tisp_msca_chx_cfg_load:3
KEEPV1
GLOBAL mscaler mscaler 2304
GLOBAL msca msca 168
