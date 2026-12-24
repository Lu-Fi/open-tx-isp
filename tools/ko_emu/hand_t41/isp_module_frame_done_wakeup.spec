# isp_module_frame_done_wakeup (t41, openimp #1943): the argument points at the event record, source word +0 (stock 0xc968
# copies 4 bytes); 0x12 = MDNS frame done sets frame_done_cond_mdns and wakes frame_done_wq_mdns (3, 1, 0).  A random u32
# argument faulted on both sides before the compare.  RET none on the wake path only: there the stock $v0 is what the void
# __wake_up left; on the other path (source != 0x12) the return value 18 is compared.  frame_done_cond_mdns is not compared: ours never reads it and the compiler drops the store.
isp_module_frame_done_wakeup isp_module_frame_done_wakeup none st:16:0=0x12
isp_module_frame_done_wakeup isp_module_frame_done_wakeup v0 st:16:0=0x11,0x13,0,0x112
CALLS __wake_up:4
PTRSYM frame_done_wq_mdns:12
GLOBAL frame_done_wq_mdns frame_done_wq_mdns 12
