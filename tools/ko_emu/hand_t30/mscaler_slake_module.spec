# mscaler_slake_module (T30 stock 0x173d0, openimp #2352): sd is the first member of the mscaler device (dev_priv = sd, 0xd4=&0);
# writel(2, mscaler base 0x1745c), lock, state/outputs(+0x138, 144 B)/inputs(+0x144, 92 B) to 1, clocks off in reverse (0x174c8),
# private_spin_unlock_irqrestore(mscaler+0xdc) 0x174e0.
mscaler_slake_module mscaler_slake_module v0 nest:512:0xd4=&0:0xe8=1,2,3,4:0xb8=[buf:16]:0xbc=[buf:32]:0xc0=0,1,2,4:0x138=[buf:512]:0x13c=0,1,3:0x144=[buf:512]:0x148=0,1,2,5
mscaler_slake_module mscaler_slake_module v0 nest:512:0xd4=0,0xfffff001
mscaler_slake_module mscaler_slake_module v0 r:0:0
CALLS private_clk_disable:1 private_clk_enable:1 arch_local_irq_save:0=0x55 arch_local_irq_restore:1 private_spin_unlock_irqrestore:2 preempt_schedule:0 mscaler_core_ops_init:2
MAP 0x00720000 0x40 8=0,4,0x14
GP 0x00720000
KEEPV1
