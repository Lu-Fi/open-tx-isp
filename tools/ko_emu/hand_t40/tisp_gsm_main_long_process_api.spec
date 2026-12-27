# hand spec (openimp #2505): vendor tisp_gsm_main_long_process_api (tx-isp-t40.ko b311092b).  The generated spec traps
# fix_point_mult2 / fix_point_div, which take and return 64-bit values: the o32 padding register and the high result word of a
# trapped call hold leftovers that differ between the two objects.  Here both sides run their own helpers, the histogram has
# its 256 bins, and the lock calls are compared.  The edge bytes (+0x414..0x417) are random: every range length runs.
tisp_gsm_main_long_process_api tisp_gsm_main_long_process_api v0 nest:4:0=[s32s:256:0:20000]
tisp_gsm_main_long_process_api tisp_gsm_main_long_process_api v0 nest:4:0=[buf:1024]
tisp_gsm_main_long_process_api tisp_gsm_main_long_process_api v0 nest:4:0=[out:1024]
CALLS __private_spin_lock_irqsave:1!1:4 private_spin_unlock_irqrestore:2
PTRSYM main_gsm_slock_hist
GLOBAL tisp_gsm_main_hist tisp_gsm_main_hist 1052
GLOBAL tisp_gsm_main_hist_last tisp_gsm_main_hist_last 1052
