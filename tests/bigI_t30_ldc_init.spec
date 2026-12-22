ldc_core_ops_init ldc_core_ops_init v0 nest:256:212=[nest:0x200:376=0,1,2,3,4:272=[buf:16]:508=0,0,0x00710000] r:0:1
ldc_core_ops_init ldc_core_ops_init v0 r:0xfffff001:0xffffffff r:0:1
ldc_core_ops_init ldc_core_ops_init v0 r:0:0 r:0:1
ldc_core_ops_init ldc_core_ops_init v0 st:256:212=0,0xfffff001,0xffffffff r:0:1
CALLS private_reset_tx_isp_module:1=0,0,-5 filp_open:3@0:64:z=-2,0x00700000,0x00700000 __kmalloc:2=0x00710000,0 vfs_read:4 filp_close:2 memcpy:1@1:16 isp_printf:3@1:64:z printk:1@0:64:z snprintf:4@0:0@2:64:z memset:3@0:0 arch_local_irq_save:0=0x55 private_spin_unlock_irqrestore:2 ldc_frame_channel_streamoff:1 kfree:1
MAP 0x00700000 256 12=0x00700040 104=0x00700080 176=24,1128,64,28 180=0,0,0,1
MAP 0x00710000 2048 16=0,1104,40,0 20=0,0,0,7
GLOBAL ldc_user_params ldc_user_params 4 w:0:0,1
GLOBAL ldc_params_nums ldc_params_nums 4
GLOBAL ldc_params_version ldc_params_version 16
KEEPV1
