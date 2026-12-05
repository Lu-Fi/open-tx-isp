# openimp #1213: vendor tisp_hv_flip_enable vs tx-isp-t23.ko 7695c89c (flags into the vmalloc scratch, MSCA setter, vfree)
tisp_hv_flip_enable tisp_hv_flip_enable v0 u32 r:0:255
CALLS private_vmalloc|vmalloc:1=alloc tisp_msca_api_set_mirr_flip:1@1:0x90c private_vfree|vfree:1
