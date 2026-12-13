tisp_mdns_deinit tisp_mdns_deinit v0 r:0:0
# RUN-VENDOR private_kfree private_vfree
ONOP t41_heapwatch_mark
CALLS vfree:2 kfree:2
GLOBAL mdns_info mdns_info 4 @INFO@
GLOBAL tpm_cb tpm_cb_storage 336
