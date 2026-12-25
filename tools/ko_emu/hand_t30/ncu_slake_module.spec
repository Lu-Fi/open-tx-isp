# ncu_slake_module (T30 stock 0x12d14, openimp #2352): clocks off in reverse order (0x12dc8 addiu s0,s0,-1 / 0x12dd0 bgez),
# inside spin_lock_irqsave(&ncu->slock) (irq save 0x12da0 + gp preempt_count++ 0x12db0) .. private_spin_unlock_irqrestore(ncu+0x1a8) 0x12dec.
ncu_slake_module ncu_slake_module v0 nest:512:0xd4=[st:0x500:0x174=1,2,3,4]:0xbc=[buf:32]:0xc0=0,1,2,4
ncu_slake_module ncu_slake_module v0 nest:512:0xd4=0,0xfffff001
ncu_slake_module ncu_slake_module v0 r:0:0
CALLS private_clk_disable:1 private_clk_enable:1 arch_local_irq_save:0=0x55 arch_local_irq_restore:1 private_spin_unlock_irqrestore:2 preempt_schedule:0 ncu_core_ops_init:2
MAP 0x00720000 0x40 8=0,4,0x14
GP 0x00720000
KEEPV1
