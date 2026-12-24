# aisp_core_debug_show (t41, openimp #1943): seq_file.private (+76) points at the AISP state (name pointer +0xc8, mutex +132)
# or is NULL; the mutex calls are recorded with their argument (stock 0x8348).  A random private pointer faulted on both
# sides before anything was compared.
aisp_core_debug_show aisp_core_debug_show v0 nest:128:76=[nest:256:0xc8=[buf:16]]
aisp_core_debug_show aisp_core_debug_show v0 st:128:76=0
CALLS private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1 private_seq_printf:1
KEEPV1
