# ldc_activate_module (T30 stock 0x146cc, openimp #2352): state 1 -> clocks on, out/in fifo init, state 2, inside
# spin_lock_irqsave(&ldc->slock) (0x14748) .. private_spin_unlock_irqrestore(ldc+0x1dc) 0x147ac.
ldc_activate_module ldc_activate_module v0 nest:512:0xd4=[st:0x500:0x178=1,2,3]:0xbc=[buf:32]:0xc0=0,1,2,4
ldc_activate_module ldc_activate_module v0 nest:512:0xd4=0,0xfffff001
ldc_activate_module ldc_activate_module v0 r:0:0
CALLS private_clk_disable:1 private_clk_enable:1 arch_local_irq_save:0=0x55 arch_local_irq_restore:1 private_spin_unlock_irqrestore:2 preempt_schedule:0
MAP 0x00720000 0x40 8=0,4,0x14
GP 0x00720000
KEEPV1
