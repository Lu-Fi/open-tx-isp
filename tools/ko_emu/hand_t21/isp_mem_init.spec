# isp_mem_init (T21, openimp #539): the stock ispmem block is an unnamed .bss static (.bss+0x2010, 0x1ac bytes, stock
# 0x64c8..0x6540); the function returns a pointer into it and passes its address to the callees: PTRSYM tokens make the
# addresses comparable (returned value, call arguments, stored words).
# Open (2026-12-22): stock returns its first free-list node at ispmem+0xc; ours keeps the nodes in its own pool, so the
# returned address still differs (layout, not a value deviation).
isp_mem_init isp_mem_init v0
CALLS private_get_isp_priv_mem:2 __mutex_init:2
KEEPV1
PTRSYM .bss+0x2010|ispmem:0x1ac
GLOBAL .bss+0x2010 ispmem 0x1ac
