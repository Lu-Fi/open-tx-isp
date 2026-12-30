# hand spec (openimp #2623): stock tisp_s_Gamma (tx-isp-t23.ko 0x65d6c): the 258-byte curve goes to the active bank (tparams + 0x15998),
# to tisp_api_gamma_param_set(channel, curve) and to the day and night banks (+0x2898).  The whole banks are compared.
tisp_s_Gamma tisp_s_Gamma v0 u32 buf:258
# RUN-OURS tx_isp_gamma_plus_fix
CALLS tisp_api_gamma_param_set:2@1:258
GLOBAL tparams tparams 166212
GLOBAL tparams_day tparams_day 4 p:0:79856
GLOBAL tparams_night tparams_night 4 p:0:79856
KEEPV1
