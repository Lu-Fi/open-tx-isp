# hand state spec (openimp #539): vendor tx_isp_core_probe (tx-isp-t21.ko 0x338a8), like hand_t40/tx_isp_core_probe.spec.
# private_kmalloc answers with one of two zeroed windows or NULL (first call = the 0x1a0-byte core device, second = the
# output channels, 0xa0 bytes each); tx_isp_subdev_init (0 or an error) fills the device head: +0xc8 the pad count,
# +0xcc the pad array (window 0x30060000), +0xe8 the state word; isp_core_tuning_init returns a window or NULL.
tx_isp_core_probe tx_isp_core_probe v0 nest:0x100:0x58=[buf:0x10]
CALLS private_platform_set_drvdata:2 private_kmalloc:2=0x30040000,0x30050000,0x30050000,0,0x30040000 tx_isp_subdev_init:3=0,0,0,0,0,0,0xfffffff4!1:0x100:0xc8=0,1,2,3:0xcc=0x30060000:0xe8=0,1,2,3 __mutex_init:1 isp_core_tuning_init:1=0x30070000,0x30070000,0 ispcore_slake_module:1 kfree:1 tx_isp_subdev_deinit:1 isp_printf:1 sensor_early_init:1
KEEPV1
PTRSYM core_subdev_ops isp_info_proc_fops ispcore_pad_event_handle
GLOBAL ispcore_sd ispcore_sd 4
MAP 0x30040000 0x1000
MAP 0x30050000 0x1000
MAP 0x30060000 0x100 0x4=0x100,0x100,0 0x28=0x100,0 0x4c=0x100,0
MAP 0x30070000 0x5000
