# openimp #1173: vendor frame_channel_vidioc_set_fmt vs tx-isp-t23.ko 7695c89c (channel record, user format via copy_from_user fill)
frame_channel_vidioc_set_fmt frame_channel_vidioc_set_fmt v0 nest:0x300:0x2c0=0,1,2 buf:0x80
frame_channel_vidioc_set_fmt frame_channel_vidioc_set_fmt v0 one:0,0xfffff800,0xfffff001 buf:0x80
NOP isp_printf
CALLS private_copy_from_user:0@1:a2=0,0,0,0,0,1!0:a2:0=1,1,1,2:0x10=0,4,4,1:0x1c=8,8,8,3 private_copy_to_user:0@1:a2=0,0,0,0,0,1 tx_isp_send_event_to_remote:2@2:0x70=0,0,-515,-22
