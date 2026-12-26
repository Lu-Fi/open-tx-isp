# hand spec (openimp #1843, #539): one short-exposure AE step (vendor tx-isp-t31.ko 0x53324).  The automatic spec leaves the
# vendor pointer table IspAe1WmeanParam zero: Tiziano_ae1_fpga (0x522cc) -> ae1_weight_mean2 loads word 9 of it + 12
# (0x52224) = address 0xc.  The table is filled here as the vendor tiziano_ae_para_addr (0x53d04..0x53d80) does, so the
# vendor's block means and their copy (tisp_wdr_rx_ae1_infm) really run: wdr_block_mean1 / wdr_hist_Y1 are filled by
# tisp_ae1_get_statistics / ae1_interrupt_hist in this driver and are not compared here.
#  _ae_parameter[1] / [3]: the zone rows / columns those means loop over (at most 15, the hardware grid).
#  _exp_parameter[10] = 0..8: the history depth the vendor caches hold (docs/BEYOND_VENDOR.md, T31 short-exposure AE).
#  IspAeFlag[10] = our data_a0e08: refill of the whole history.
tisp_ae1_process_impl tisp_ae1_process_impl v0
VPTR IspAeExp 0=ae_exp_th*16
VPTR IspAe1WmeanParam 0=IspAeStatic+7448 4=IspAeStatic+8348 8=IspAeStatic+9248 16=IspAeStatic+10148 20=IspAeStatic+11048 24=IspAeStatic+11948 28=IspAeStatic+14772 32=IspAeStatic+15672 36=_ae_parameter
NOP isp_printf
CALLS tisp_ae1_expt:0 tisp_set_sensor_integration_time_short:1 tisp_set_ae1_ag:0 system_reg_write_ae:3
KEEPV1
GLOBAL _ae_parameter _ae_parameter 168 w:4:1,8,15 w:12:1,8,15
GLOBAL _AePointPos _AePointPos 8 w:0:10,10,8,12,16
GLOBAL _ae_reg _ae_reg 24
GLOBAL _exp_parameter _exp_parameter 44 w:40:0,1,2,3,4,5,6,7,8
GLOBAL ev1_cache ev1_cache 40
GLOBAL ad1_cache ad1_cache 40
GLOBAL ag1_cache ag1_cache 36
GLOBAL dg1_cache dg1_cache 36
GLOBAL IspAeFlag+40 data_a0e08 4 w:0:0,1,1,2
