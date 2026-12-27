# ivdc_slake_module / ivdc_activate_module (t23, openimp #2386): subdev (clock array +0xbc, clock count +0xc0, IVDC device +0xd4)
# -> device (state +0x170, lock +0x17c).  Slake: state 1 -> nothing, >= 3 -> ivdc_core_ops_init(sd, 0), state 1, clocks off
# last to first.  Activate: only from state 1, state 2, clocks on first to last.
ivdc_slake_module ivdc_slake_module v0 nest:512:0xd4=[st:0x200:0x170=0,1,2,3,4]:0xbc=[buf:32]:0xc0=0,1,2,4
ivdc_slake_module ivdc_slake_module v0 nest:512:0xd4=0,0xfffff001,0xfffffff4
ivdc_slake_module ivdc_slake_module v0 r:0:0
ivdc_activate_module ivdc_activate_module v0 nest:512:0xd4=[st:0x200:0x170=0,1,2,3,4]:0xbc=[buf:32]:0xc0=0,1,2,4
ivdc_activate_module ivdc_activate_module v0 nest:512:0xd4=0,0xfffff001,0xfffffff4
ivdc_activate_module ivdc_activate_module v0 r:0:0
CALLS __private_spin_lock_irqsave:1 private_spin_unlock_irqrestore:1 private_clk_disable|clk_disable:1 private_clk_enable|clk_enable:1 ivdc_core_ops_init:2
KEEPV1
