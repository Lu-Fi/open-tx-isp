# openimp #1173: vendor ispcore_frame_channel_streamoff vs tx-isp-t23.ko 7695c89c (pad -> owner sd -> core, channel data pointer)
ispcore_frame_channel_streamoff ispcore_frame_channel_streamoff v0 nest:0x40:0=[nest:0x100:0xd4=[nest:0x200:0x160=0,0,0,1:0x1d0=0:0x120=[buf:0xc0]]]:0x20=[nest:0xb0:0x74=3,4,4]:4=0x04000000,0x03000000,0
NOP isp_printf
CALLS __private_spin_lock_irqsave:1 private_spin_unlock_irqrestore:2 tx_isp_send_event_to_remote:3
