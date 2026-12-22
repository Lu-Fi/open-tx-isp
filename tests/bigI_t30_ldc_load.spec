# ldc_core_ops_init(on=1) parameter-file load (OEM ldc_load_parameters inlined, ko 0x13ff0..0x14254): reset ok, no user
# table yet, state 2, file open; header size 40 / 1100 against i_size 64 / 1124 and the CRC of the fixed data words
# (right for 40, right for 1100, wrong) so that the accept path (ldc_user_params, ldc_params_nums, version copy), the
# size reject and the CRC reject all run (openimp #539, tr-t30c).
ldc_core_ops_init ldc_core_ops_init v0 nest:256:212=[nest:0x200:376=2:272=[buf:16]:508=0,0x00710000] r:1:1
CALLS private_reset_tx_isp_module:1=0 filp_open:3@0:64:z=0x00700000 __kmalloc:2=0x00710000 vfs_read:4 filp_close:2 memcpy:1@1:16 isp_printf:3@1:64:z printk:1@0:64:z snprintf:4@0:0@2:64:z memset:3@0:0 arch_local_irq_save:0=0x55 private_spin_unlock_irqrestore:2 ldc_frame_channel_streamoff:1 kfree:1
MAP 0x00700000 256 12=0x00700040 104=0x00700080 176=64,1124 180=0
MAP 0x00710000 2048 16=40,1100 20=0xf34f8c0a,0x1d41fc34,7 24=0x12345678 28=0x9abcdef0 60=0x0badf00d 1112=0x1112 1124=0x55aa55aa
GLOBAL ldc_user_params ldc_user_params 4 w:0:0
GLOBAL ldc_params_nums ldc_params_nums 4
GLOBAL ldc_params_version ldc_params_version 16
KEEPV1
