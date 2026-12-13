ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:0=[nest:256:208=[st:64:20=0,32]]:32=[nest:512:184=0x00740000:372=0,4,4:404=[nest:16:0=^404:4=^404]:408=*404+0:412=0,0x1234:416=0,1]:4=0,0x100,0x100:20=0,32 r:0x3000004:0x3000007 buf:128
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:0=[nest:256:208=[st:64:20=0,32]]:32=[nest:512:184=0x00740000:372=0,4,4:404=&404:408=&404:412=0,0x1234:416=0,1]:4=0x100:20=0,32 r:0x3000004:0x3000007 buf:128
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:0=[nest:256:208=[st:64:20=0,32]]:32=[nest:512:184=0x00740000:372=0,4,4:404=&404:408=&404:412=0,0x1234:416=0,1]:4=0x100:20=0,32 r:0x3000005:0x3000006 r:0:0
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:4=0,0x100 r:0x3000000:0x3000000 buf:128
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:4=0,0x100 r:0x3000008:0x30000ff buf:128
CALLS arch_local_irq_save:0=0x55 arch_local_irq_restore:1 tx_isp_reg_set:5 preempt_schedule:0 tx_isp_send_event_to_remote:3 ncu_frame_channel_streamoff:1
MAP 0x00740000 0x100 4=0,0x10000,0xffffffff
MAP 0x00720000 0x40 8=0,4,0x14
GP 0x00720000
KEEPV1
