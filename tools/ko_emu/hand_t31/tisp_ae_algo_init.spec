# hand spec (openimp #1878, #539): custom AE library on / off (vendor tx-isp-t31.ko 0x55c0c).  The automatic spec runs the
# vendor private_kmalloc, which calls through the OS function table (.bss + 336, set at probe, zero here): 0x9798 loads
# address 0x190.  Both allocators return the same scratch block 0x00740000 here (compared after the call); its size and
# flags are compared by tests/t31_binoracle block p1878 (ours inlines kmalloc(0x42c) to kmem_cache_alloc(cache, flags)).
#  tisp_ae_get_hist_custome fills the 1068 bytes with the same data on both sides.  attr: never NULL when enable is 1
#  (the vendor stores through it unchecked; tx_isp_set_ae_algo_open passes its kernel copy).
tisp_ae_algo_init tisp_ae_algo_init v0 r:0:2 buf:128
tisp_ae_algo_init tisp_ae_algo_init v0 u32 buf:128
PTRSYM kmalloc_caches
MAP 0x00740000 0x430
CALLS private_kmalloc|kmem_cache_alloc:0=0x00740000 tisp_ae_get_hist_custome:1!0:1068 private_kfree|kfree:1
KEEPV1
GLOBAL ta_custom_en ta_custom_en 4
GLOBAL tisp_ae_ctrls tisp_ae_ctrls 152
