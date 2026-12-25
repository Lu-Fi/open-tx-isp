# ldc_slake_module (T30 stock 0x14594, openimp #2352): clocks off in reverse order (0x14648 / 0x14650 bgez) inside
# spin_lock_irqsave(&ldc->slock) .. private_spin_unlock_irqrestore(ldc+0x1dc) 0x1466c, then the user parameter table at +0x1fc is freed.
ldc_slake_module ldc_slake_module v0 nest:512:0xd4=[st:0x500:0x178=1,2,3,4:0x1fc=0,0x00780000]:0xbc=[buf:32]:0xc0=0,1,2,4
ldc_slake_module ldc_slake_module v0 nest:512:0xd4=0,0xfffff001
ldc_slake_module ldc_slake_module v0 r:0:0
CALLS private_clk_disable:1 private_clk_enable:1 arch_local_irq_save:0=0x55 arch_local_irq_restore:1 private_spin_unlock_irqrestore:2 preempt_schedule:0 ldc_core_ops_init:2 kfree:1
MAP 0x00720000 0x40 8=0,4,0x14
GP 0x00720000
KEEPV1
