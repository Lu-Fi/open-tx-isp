# tisp_gsm_interrupt_hist (t41, openimp #1943 / #2193): the status (0x1b004) and count (0x1b044) reads cycle through
# 1,1,0,2,2,1,0, so the pairs (1,1) (1,0) (0,2) (2,2) (2,1) (0,1) occur; the level of the "not ready" message is recorded.
# The pushed event record (a1) is compared at its only initialised word (+8 = event id 16, OEM 0x66b40); the push
# return cycles 0,-1,3 so a function that returns the push result instead of 2 (OEM 0x66b6c) is caught.  The GSM RAM
# read takes no argument (OEM tisp_gsm_read_ram 0x669ac overwrites a0 before any use; the call passes a stale a0).
tisp_gsm_interrupt_hist tisp_gsm_interrupt_hist v0 
CALLS system_reg_read:1=1,1,0,2,2,1,0 tisp_gsm_read_ram:0 tisp_event_push:2@1:48:w8=0,-1,3 isp_printf:1
KEEPV1
GLOBAL __pow2_lut __pow2_lut 132
