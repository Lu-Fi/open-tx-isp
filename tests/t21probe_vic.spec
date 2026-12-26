# hand state spec (openimp #539): vendor tx_isp_vic_probe (tx-isp-t21.ko 0xc38).  pdev +0x58 = platform data (bytes +2 / +3 go into the
# "Failed to init isp module" note).  private_kmalloc answers with one window or NULL, tx_isp_subdev_init with 0 or an error:
# both failure exits and the good path run.  Compared: return value, call log with the addresses of the tables handed over,
# the device block and dump_vsd (our test_addr copy is write-only and dropped by the compiler).
tx_isp_vic_probe tx_isp_vic_probe v0 nest:0x100:0x58=[buf:0x10]
CALLS private_kmalloc:2=0x30040000,0x30040000,0x30040000,0 tx_isp_subdev_init:3=0,0,0,0xfffffff4 private_platform_set_drvdata:2 kfree:1 __mutex_init:1 private_init_completion:1 isp_printf:1
KEEPV1
PTRSYM vic_subdev_ops isp_vic_frd_fops
GLOBAL dump_vsd dump_vsd 4
MAP 0x30040000 0x1000
