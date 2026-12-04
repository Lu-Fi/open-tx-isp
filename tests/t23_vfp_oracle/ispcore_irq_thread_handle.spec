# openimp #1173: vendor ispcore_irq_thread_handle vs tx-isp-t23.ko 7695c89c (sd without sensor event ops; core with the seven pending sensor requests at +0x184, sensor busy flag, flip request)
ispcore_irq_thread_handle ispcore_irq_thread_handle v0 nest:0x100:0xc4=[nest:0x20:0xc=0]:0xd4=[nest:0x240:0x22c=0,1:0x184=0,1:0x18c=0,1:0x194=0,1:0x19c=0,1:0x1a4=0,1:0x1ac=0,1,2,2:0x1b4=0,1:0x120=[nest:0x100:0xf4=0,0,1]:0x174=0,1:0x178=0,1]
NOP isp_printf tisp_s_mscaler_hvflip_mask
KEEPV1
CALLS tisp_msca_Shd_ctrl:1 tisp_set_frame_drop:2@2:12:w0,4,8 ispcore_sensor_ops_ioctl:2@2:4 tisp_hv_flip_enable:2
