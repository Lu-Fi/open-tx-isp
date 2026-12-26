# hand spec (openimp #1972, #539): AF init (vendor tx-isp-t21.ko 0x2f020).  system_irq_func_set runs on both sides, so
# irq_func_cb is compared after the call: slot 19 (byte 0x4c) must hold af_interrupt_static (PTRSYM: the address is
# different per object, the token is not), every other slot must keep its value.  The automatic spec compared the raw
# address there.  The params refresh and the register writer have their own specs and are trapped (call order compared).
tiziano_af_init tiziano_af_init v0 u32 u32
# RUN-VENDOR system_irq_func_set
# RUN-OURS system_irq_func_set
CALLS tiziano_af_params_refresh:0 tiziano_af_set_regs:0
KEEPV1
PTRSYM af_interrupt_static
GLOBAL irq_func_cb irq_func_cb 128
GLOBAL af_attr af_attr 24
GLOBAL IspAfStaticParam IspAfStaticParam 56
GLOBAL AFParam_Tilt AFParam_Tilt 20
GLOBAL stAFParam_ThresEnable stAFParam_ThresEnable 52
GLOBAL stAFParam_Zone stAFParam_Zone 144
