# tisp_hldc_deinit (t41, openimp #1820 / #1456): the generated spec passes a random u32 channel, so the vendor indexes its slot
# array far outside .bss (ALIAS-MMIO, no verdict).  Hand spec: channel 0..3, live slot(s), the PM hook table tpm_cb compared.
tisp_hldc_deinit tisp_hldc_deinit v0 r:0:3
# RUN-VENDOR private_kfree
ONOP t41_heapwatch_mark
CALLS kfree:1
GLOBAL hldc_info hldc_info 8 p:0:64 p:4:64
GLOBAL tpm_cb tpm_cb_storage 336
