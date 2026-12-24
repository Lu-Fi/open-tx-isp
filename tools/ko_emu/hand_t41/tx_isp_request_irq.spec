# hand state spec (openimp #1812): the nightly spec minus the intended beyond-vendor IRQ_NOAUTOEN difference only.
# Vendor 0xd938 disables the line after the request (private_disable_irq: NOP here, not run); ours requests it with
# IRQ_NOAUTOEN instead (irq_modify_status: ONOP). disable_irq stays recorded, so a disable on our side still mismatches.
# openimp #1943: the level of the "parameters are invalid" message is recorded (isp_printf:1, no longer a NOP).
# The flag itself is guarded by tests/check_irq_noautoen_1812.sh (t41_irq_reload_1812_check).
tx_isp_request_irq tx_isp_request_irq v0 u32 u32
# RUN-OURS isp_irq_thread_handle isp_irq_handle tx_isp_enable_irq tx_isp_disable_irq
# RUN-VENDOR private_platform_get_irq private_request_threaded_irq
NOP private_spin_lock_init private_disable_irq
ONOP irq_modify_status
CALLS platform_get_irq:2 request_threaded_irq:2 disable_irq:2 isp_printf:1 enable_irq:2
KEEPV1
