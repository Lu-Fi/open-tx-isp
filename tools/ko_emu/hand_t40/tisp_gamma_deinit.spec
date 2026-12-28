# hand spec (openimp #2573): vendor tisp_gamma_deinit (tx-isp-t40.ko b311092b, 0x48ef8).  Its table gamma_para[2] is .bss+0x4320.
# The generated spec passes any channel: from 2 on both sides read the next object behind their table, which is another one
# (vendor "stopped: Read from unaligned memory" at channel 2), and random words as the context.  Every caller passes 0 or 1.
# Here: both channels, a context of five words, each buffer present or 0; the order of the frees and the cleared slot are compared.
tisp_gamma_deinit tisp_gamma_deinit v0 r:0:1
CALLS private_kfree:1
GLOBAL .bss+0x4320 t40_gamma_ctx_tab 8 q:0:20:z:b0=0,16:b4=0,16:b8=0,16:b12=0,16:b16=0,16 w:4:0
