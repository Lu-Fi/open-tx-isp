# hand state spec (openimp #1788): copy of tests/bigI_t30_msc_off.spec; RET none: the OEM .isra.0 returns a stale v0 (li v0,4 at 0x16780) that both callers drop (mscaler_pad_event_handle 0x17298 move v0,zero)
mscaler_frame_channel_streamoff.isra.0 mscaler_frame_channel_streamoff_isra_0 none nest:64:4=0x04000000,0x03000000,0x04000000:32=[nest:160:76=0,1,2:80=0,3,4,4:12=0x34524742,0x50424752,0x3231564e:100=[st:400:184=0x00730000]:124=[nest:16:0=^124:4=^124]:128=*124+0]
mscaler_frame_channel_streamoff.isra.0 mscaler_frame_channel_streamoff_isra_0 none nest:64:4=0x04000000:32=[nest:160:76=0,1,2:80=4:12=0x34524742,0x50424752,0x3231564e:100=[st:400:184=0x00730000]:124=&124:128=&124]
CALLS arch_local_irq_save:0=0x55 arch_local_irq_restore:1 tx_isp_reg_set:5 msleep:1 preempt_schedule:0
MAP 0x00730000 0x400 8=0,0xffffffff,0,7
MAP 0x00720000 0x40 8=0,4,0x14
GP 0x00720000
KEEPV1
