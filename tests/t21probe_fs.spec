# hand state spec (openimp #539): vendor tx_isp_fs_probe (tx-isp-t21.ko 0x798c), like hand_t40/tx_isp_fs_probe.spec.  The device (0xe8
# bytes) and the channel array (0x2c0 bytes each) are heap blocks compared after the call; tx_isp_subdev_init fills the
# device head: +0xc8 the pad count 0..3, +0xcc the pad array (window, pad type byte at +5).  The registration succeeds
# here: after a failed one stock (0x7bc8) never takes channel 0 down and frees only the device; ours releases everything
# (docs/BEYOND_VENDOR.md, tools/ko_emu/oracle_t21_cov_539.py).
tx_isp_fs_probe tx_isp_fs_probe v0 nest:0x100:0x58=[buf:0x10]
CALLS private_platform_set_drvdata:2 sprintf:3 private_kmalloc:2=alloc tx_isp_subdev_init:3=0,0,0,0,0xfffffff4!1:0xe8:0xc8=0,1,2,3:0xcc=0x00310000 private_misc_register:1 private_misc_deregister:1 __mutex_init:1 __init_waitqueue_head:1 private_init_completion:1 kfree:1 tx_isp_subdev_deinit:1 isp_printf:1
KEEPV1
PTRSYM fs_subdev_ops isp_framesource_fops fs_channel_ops frame_chan_event
MAP 0x00310000 0x100 4=0x00000100,0x00010101,0,0x00010102 0x28=0x00000101,0 0x4c=0x00010102,0
