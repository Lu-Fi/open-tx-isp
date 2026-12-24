# tisp_gamma_deinit (t41, openimp #1820 / #1456): the generated spec passes a random u32 channel, so the vendor indexes its slot
# array far outside .bss (ALIAS-MMIO, no verdict).  Hand spec: channel 0..3, live slot(s), the PM hook table tpm_cb compared.
# Single-slot block: channels 1..3 find no slot on either side (ours has none there by design, #1456; the vendor word is 0 here).
tisp_gamma_deinit tisp_gamma_deinit v0 r:0:3
# RUN-VENDOR private_kfree
ONOP t41_heapwatch_mark
CALLS kfree:1
GLOBAL gamma_info gamma_info 4 p:0:64
GLOBAL tpm_cb tpm_cb_storage 336
