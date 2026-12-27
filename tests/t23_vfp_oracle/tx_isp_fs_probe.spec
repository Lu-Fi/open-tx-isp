# openimp #2106: misc_register always succeeds here. After a failure ours undoes channel 0, the channel block, clocks and pads as
# well (stock leaves framechan0 registered in freed memory, docs/BEYOND_VENDOR.md); that path runs in tests/t23_fs_probe_fail_2106.py (channel 0, 1, 2).
# openimp #1173: vendor tx_isp_fs_probe vs tx-isp-t23.ko 7695c89c (subdev_init fills the subdev: pad count 0..3, pads at 0x1000; channel records from kmalloc)
tx_isp_fs_probe tx_isp_fs_probe v0 nest:0x60:0x58=[buf:8]
MAP 0x1000 0x100 4=0x0100,0x0101 0x28=0x0101,0x0001,0x0101 0x4c=0x0102,0x0002 0x1c=0 0x40=0 0x64=0
NOP isp_printf private_spin_lock_init
PTRSYM fs_channel_ops isp_framesource_fops frame_chan_event fs_subdev_ops
CALLS private_kmalloc:2=alloc tx_isp_subdev_init:3=0,0,0,0,0,-12!1:0xe8:0xc8=0,1,2,3,3,2:0xcc=0x1000 private_misc_register:1=0 private_misc_deregister|misc_deregister:1 __vb2_queue_cancel:1 __vb2_queue_free:2 private_raw_mutex_init:1 private_init_waitqueue_head:1 private_init_completion:1 sprintf:1 private_platform_set_drvdata|dev_set_drvdata:0 private_kfree|kfree:1
