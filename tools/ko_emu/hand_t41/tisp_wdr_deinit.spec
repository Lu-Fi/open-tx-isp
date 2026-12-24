# tisp_wdr_deinit (t41, openimp #1820 / #1456 #1457): the generated spec passes a random u32 channel, so the vendor indexes its slot
# array far outside .bss (ALIAS-MMIO, no verdict).  Hand spec: channel 0..3, live slot(s), the PM hook table tpm_cb compared.
# Single-slot block: channels 1..3 find no slot on either side (ours has none there by design, #1456; the vendor word is 0 here).
tisp_wdr_deinit tisp_wdr_deinit v0 r:0:3
# RUN-OURS system_reg_write tisp_wdr_process_deinit
# RUN-VENDOR private_kfree
ONOP t41_heapwatch_mark t41_tmo_stream_stop
CALLS kfree:1
GLOBAL wdr_info wdr_info 4 p:0:64
GLOBAL wdr_hist_R0 wdr_hist_R0 4
GLOBAL wdr_hist_G0 wdr_hist_G0 4
GLOBAL wdr_hist_B0 wdr_hist_B0 4
GLOBAL wdr_hist_R1 wdr_hist_R1 4
GLOBAL wdr_hist_G1 wdr_hist_G1 4
GLOBAL wdr_hist_B1 wdr_hist_B1 4
GLOBAL tpm_cb tpm_cb_storage 336
