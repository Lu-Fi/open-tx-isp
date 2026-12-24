# isp_free_buffer (t41, openimp #1943): reserved-memory block list state. Head pointer (stock .bss+828, ours t41_isp_mem_head)
# -> block A {used +0, prev +4, next +8, address +12 = 0x1000, size +16 = 0x1000} -> block B (free and adjacent 0x2000,
# used, or free and not adjacent); the argument is A's address, B's address or random.  With an empty list (generated spec)
# neither the free nor the merge loop ran.
isp_free_buffer isp_free_buffer v0 r:0x1000:0x1000
isp_free_buffer isp_free_buffer v0 r:0x2000:0x2000
isp_free_buffer isp_free_buffer v0 u32
NOP private_mutex_lock private_mutex_unlock
GLOBAL .bss+828 t41_isp_mem_head 4 q:0:20:b0=0,1:b12=0:b13=0x10:b14=0:b15=0:b16=0:b17=0x10:b18=0:b19=0:@8=20/x0=0000000000000000000000000020000000100000,0100000000000000000000000020000000100000,0000000000000000000000000050000000100000
