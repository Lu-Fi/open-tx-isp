# hand state spec (openimp #539): vendor tx_isp_core_probe (tx-isp-t40.ko b311092b, 0x7ae18) vs the unit's function.
# pdev: +0x5c platform data (bytes +2 / +3 go into the "Failed to init isp module" note).
# private_kmalloc answers with one of two zeroed windows or NULL (first call = the 0x620-byte core device, second =
# the output channels, 0xd8 bytes each): both -12 / -22 exits and the good path run.
# tx_isp_subdev_init (0 or an error) fills the first 0x110 device bytes: +0x100 the pad count 0..6, +0x104 the pad
# array (window 0x30060000, 0x24 bytes per pad, byte +5 = pad enabled).  isp_core_tuning_init returns a tuning
# window (word +0x7c goes to device +0x34) or NULL (slake when the state word +0x128 is above 1, free, deinit).
# The answer list keeps the two allocations of one case apart (the second call is the 4th recorded call).
# One vendor branch direction cannot run: +0x33c F (a pad index below 2 that is neither 1 nor 0).
# Compared: return value, call log, both kmalloc windows, the pad array, pdev (drvdata) and ispcore_sd.
# The vendor's private_spin_lock_init / private_raw_mutex_init / private_platform_set_drvdata wrappers run (ours has
# them in line); isp_printf is compared by its level only (ours keeps the formats in named objects, the harness
# pairs only anonymous strings).
tx_isp_core_probe tx_isp_core_probe v0 nest:0x200:0x5c=[buf:0x10]
CALLS private_kmalloc:2=0x30040000,0x30050000,0x30050000,0,0x30040000 tx_isp_subdev_init:3=0,0,0,0,0,0,0xfffffff4!1:0x130:0x100=0,1,2,5,6:0x104=0x30060000:0x128=0,1,2,4 __mutex_init:1 isp_core_tuning_init:1=0x30070000,0x30070000,0 sensor_early_init:1 ispcore_slake_module:1 tx_isp_subdev_deinit:1 private_kfree:1 isp_printf:1
KEEPV1
PTRSYM core_subdev_ops isp_info_proc_fops ispcore_pad_event_handle|regtrace_ispcore_pad_event_handle
# ours-only flight recorder (regtrace_fr_mark): off
SETO regtrace_panic_dump_phys 0
GLOBAL ispcore_sd ispcore_sd 4
MAP 0x30040000 0x1000
MAP 0x30050000 0x1000
MAP 0x30060000 0x100 0x4=0x100,0x100,0 0x28=0x100,0 0x4c=0x100,0 0x70=0x100,0 0x94=0x100,0x100,0 0xb8=0x100,0
MAP 0x30070000 0x100 0x7c=0x1234,0x89abcdef
