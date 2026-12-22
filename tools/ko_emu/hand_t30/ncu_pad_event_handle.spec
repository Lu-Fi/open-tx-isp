# hand state spec (openimp #1788): call shapes of tests/bigI_t30_ncu_pad.spec + bigI_t30_ncu_fmt.spec, CALLS/MAP merged; RET v0: the OEM returns int (move v0,s2 at 0x12fb4), $v1 is a stale lbu 5(a0)
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:0=[nest:256:208=[st:64:20=0,32]]:32=[nest:512:184=0x00740000:372=0,4,4:404=[nest:16:0=^404:4=^404]:408=*404+0:412=0,0x1234:416=0,1]:4=0,0x100,0x100:20=0,32 r:0x3000004:0x3000007 buf:128
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:0=[nest:256:208=[st:64:20=0,32]]:32=[nest:512:184=0x00740000:372=0,4,4:404=&404:408=&404:412=0,0x1234:416=0,1]:4=0x100:20=0,32 r:0x3000004:0x3000007 buf:128
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:0=[nest:256:208=[st:64:20=0,32]]:32=[nest:512:184=0x00740000:372=0,4,4:404=&404:408=&404:412=0,0x1234:416=0,1]:4=0x100:20=0,32 r:0x3000005:0x3000006 r:0:0
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:4=0,0x100 r:0x3000000:0x3000000 buf:128
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:4=0,0x100 r:0x3000008:0x30000ff buf:128
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:0=[nest:256:8=[buf:16]:208=[st:32:4=0x03000000:20=0,0x10]]:32=[nest:0x1d0:184=0x00740000:296=1280,1920,64:300=720,1080,32:316=0x100,0x40:276=1920,640:280=1080,360:392=[buf:64]:400=0,1,2:420=0,0x1234:128=0,1:132=0x70000f10:136=0x70000f00:208=[st:32:4=0x03000000,0x02000000:20=0,0x10,0x10]]:4=0,0x03000200,0x03000200,0x02000200,0x03000100:20=0,0,0x10 r:0x3000001:0x3000003 st:0x50:4=1280,1920,4096:8=720,1080,2160:12=0x3231564e,0x3132564e,0x12345678
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:0=[nest:256:8=[buf:16]:208=[st:32:4=0x03000000:20=0,0x10]]:32=[nest:0x1d0:184=0x00740000:296=1280,1920,64:300=720,1080,32:316=0x100,0x40:276=1920,640:280=1080,360:392=[buf:64]:400=0,1,2:420=0,0x1234:128=0,1:132=0x70000f10:136=0x70000f00:208=[st:32:4=0x03000000,0x02000000:20=0,0x10,0x10]]:4=0x03000200 r:0x3000001:0x3000001 r:0:0
ncu_pad_event_handle ncu_pad_event_handle v0 nest:64:32=0:4=0x03000200 r:0x3000001:0x3000001 buf:0x50
FN disable_cb enable_cb
CALLS arch_local_irq_save:0=0x55 arch_local_irq_restore:1 tx_isp_reg_set:5 preempt_schedule:0 tx_isp_send_event_to_remote:3=0,-515,-5,0,-1,0,-515 ncu_frame_channel_streamoff:1 disable_cb:1 enable_cb:1 private_mutex_lock:1 private_mutex_unlock:1 isp_printf:2@1:20 isp_malloc_buffer:1=0x00780000,0 isp_free_buffer:1 private_spin_unlock_irqrestore:2
MAP 0x00740000 0x100 4=0,0x10000,0xffffffff
MAP 0x00720000 0x40 8=0,4,0x14
GP 0x00720000
KEEPV1
