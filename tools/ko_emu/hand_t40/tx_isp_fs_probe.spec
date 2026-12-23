# tx_isp_fs_probe (t40, vendor 0xf2c4, openimp #1848): the device (kmalloc 0x124) and the channel array (kmalloc
# 0x384 * n) are heap blocks compared after the call; tx_isp_subdev_init "fills" the device head so that the pad count
# (+0x100) is 0..3 and the pad array (+0x104) is the MAP window (pad records of 0x24 bytes, type byte at +5).  Every
# channel of a typed pad gets its queue initialised: the flag word at queue +0x18 must be the literal 0x2000.
# RUN-OURS frame_chan_event tx_isp_frame_chan_deinit __private_spin_lock_irqsave private_getrawmonotonic private_wake_up_all private_complete __vb2_queue_cancel __vb2_queue_free
# RUN-VENDOR private_platform_set_drvdata private_raw_mutex_init
tx_isp_fs_probe tx_isp_fs_probe v0 nest:256:92=[buf:16]
NOP isp_printf private_spin_lock_init
CALLS private_kmalloc:2=alloc isp_printf:0 tx_isp_subdev_init:3=0,0,0,0,-12!1:0x108:0x100=0,1,2,3:0x104=0x00310000 __mutex_init:1 private_init_waitqueue_head:1 private_init_completion:1 private_kfree:1 getrawmonotonic64:2 __wake_up:2 complete:2 tx_isp_send_event_to_remote:3
MAP 0x00310000 0x100 4=0x00000100,0x00010101,0,0x00010102 0x28=0x00000101,0 0x4c=0x00010102,0
PTRSYM isp_framesource_fops fs_subdev_ops frame_chan_event
KEEPV1
GLOBAL isp_ch0_pre_dequeue_time isp_ch0_pre_dequeue_time 4
