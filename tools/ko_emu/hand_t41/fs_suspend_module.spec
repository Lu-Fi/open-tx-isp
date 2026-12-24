# fs_suspend_module (t41, openimp #1820 / #1472): the generated spec passes a random word as the fs pointer (the read at
# +284 lands in the module image: ALIAS-MMIO).  Hand spec: a 512-byte device with the state word (+284) on the signed
# edges, and a second line for NULL / ERR_PTR (-4095..0): -EINVAL like the vendor; -4096 is the first valid pointer again
# (MAP window at 0xfffff000).  The isp_printf call of the active path is recorded (no NOP).
fs_suspend_module fs_suspend_module v0 st:512:284=0,1,2,3,0x7fffffff,0x80000000,0xffffffff
fs_suspend_module fs_suspend_module v0 r:-4096:0
CALLS isp_printf:0
KEEPV1
MAP 0xfffff000 512 284=0,1,2,3,0x80000000
GLOBAL __pow2_lut __pow2_lut 132
