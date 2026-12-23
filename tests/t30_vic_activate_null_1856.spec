# tx_isp_vic_activate_subdev (T30 stock 0xd80, openimp #1856): a NULL subdev returns -EINVAL (0xd80 beqz a0 -> 0xe60 jr ra,
# delay slot 0xe64 li v0,-22); the old lift returned 0.
tx_isp_vic_activate_subdev tx_isp_vic_activate_subdev v0 r:0:0
