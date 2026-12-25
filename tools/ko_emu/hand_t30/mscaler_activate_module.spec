# mscaler_activate_module (T30 stock 0x17540, openimp #2352): state 1 -> clocks on (forward), writel(0, mscaler base 0x175d8),
# spin_lock_irqsave(&mscaler->slock) 0x175e4, state/outputs/inputs to 2, private_spin_unlock_irqrestore(mscaler+0xdc) 0x17644.
mscaler_activate_module mscaler_activate_module v0 nest:512:0xd4=&0:0xe8=1,2,3:0xb8=[buf:16]:0xbc=[buf:32]:0xc0=0,1,2,4:0x138=[buf:512]:0x13c=0,1,3:0x144=[buf:512]:0x148=0,1,2,5
mscaler_activate_module mscaler_activate_module v0 nest:512:0xd4=0,0xfffff001
mscaler_activate_module mscaler_activate_module v0 r:0:0
CALLS private_clk_disable:1 private_clk_enable:1 arch_local_irq_save:0=0x55 arch_local_irq_restore:1 private_spin_unlock_irqrestore:2 preempt_schedule:0
MAP 0x00720000 0x40 8=0,4,0x14
GP 0x00720000
KEEPV1
