# hand spec (openimp #1791, #1788): the stock takes the 0x28-byte cluster attribute BY VALUE (10 words: $a0..$a3 + 6 on the
# stack); ours too since #1791. _awb_cluster = { w0, w3..w9, w1, w2 } (0x19670)
tisp_awb_set_cluster_awb_params tisp_awb_set_cluster_awb_params v0 u32 u32 u32 u32 u32 u32 u32 u32 u32 u32
GLOBAL _awb_cluster+0 _awb_cluster_head 12
GLOBAL _awb_cluster+12 _awb_cluster_tail 28
