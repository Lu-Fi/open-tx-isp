# ncu_activate_module (T30 stock 0x12e18, openimp #2352): state 1 -> clocks on in forward order, infifo init, state 2,
# inside spin_lock_irqsave(&ncu->slock) (0x12e94 + gp preempt_count++) .. private_spin_unlock_irqrestore(ncu+0x1a8) 0x12eec.
ncu_activate_module ncu_activate_module v0 nest:512:0xd4=[st:0x500:0x174=1,2,3]:0xbc=[buf:32]:0xc0=0,1,2,4
ncu_activate_module ncu_activate_module v0 nest:512:0xd4=0,0xfffff001
ncu_activate_module ncu_activate_module v0 r:0:0
CALLS private_clk_disable:1 private_clk_enable:1 arch_local_irq_save:0=0x55 arch_local_irq_restore:1 private_spin_unlock_irqrestore:2 preempt_schedule:0
MAP 0x00720000 0x40 8=0,4,0x14
GP 0x00720000
KEEPV1
