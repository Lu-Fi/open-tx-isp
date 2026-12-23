tisp_msca_init tisp_msca_init v0 r:0:0 r:1:4095 r:1:4095
CALLS private_kmalloc|__kmalloc:2=alloc system_reg_write:2
NOP isp_printf private_spin_lock_init
ONOP t41_note
PTRSYM tisp_msca_pm_get_regsize tisp_msca_pm_suspend tisp_msca_pm_resume
MAP 0x100000 0x18000 0x17f3c=1,640,1920,2592 0x17f40=1,360,1080,1944
GLOBAL tparamsP tparamsP_storage 4 w:0:0x80100000
GLOBAL tpm_cb tpm_cb_storage 336
GLOBAL msca_info msca_info 4
GLOBAL mscaHardParTmp mscaHardParTmp_storage 12
GLOBAL mscaHardPar mscaHardPar_storage 12
GLOBAL chx_shd_flags chx_shd_flags 1
GLOBAL s_irsca_width s_irsca_width 2
GLOBAL s_irsca_height s_irsca_height 2
