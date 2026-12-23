# tx_isp_csi_probe (t40, vendor 0x81d0, openimp #1849): the device block (kmalloc 648) is compared after the call, so
# every store of the probe counts: mapping +600, fops +56, resource +596, states +564 / +568 = 1, +612 = 1, self +268.
# The "mipi-phy" resource is the MAP window (start / end words).
# RUN-VENDOR private_platform_set_drvdata
tx_isp_csi_probe tx_isp_csi_probe v0 nest:256:92=[buf:16]
NOP isp_printf private_spin_lock_init
CALLS private_kmalloc:2=alloc tx_isp_subdev_init:3=0,0,0,-12 private_request_mem_region:2=0x00300000,0x00300000,0 private_ioremap:2=0x12340000 private_raw_mutex_init|__mutex_init:1 tx_isp_subdev_deinit:1 private_kfree:1 isp_printf:0
MAP 0x00300000 16 0=0x10022000 4=0x10022fff
PTRSYM isp_csi_fops csi_subdev_ops
GLOBAL dump_csd dump_csd 4
KEEPV1
