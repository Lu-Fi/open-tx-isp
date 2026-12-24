# tisp_hldc_para_validity_judge (t40, openimp #1943): k1 / k2 are 9-bit strengths (>= 512 is refused first), so random u32
# pairs only ever took the first return.  Ranges around 512 and inside the valid square reach the three later decisions.
tisp_hldc_para_validity_judge tisp_hldc_para_validity_judge v0 r:0:520 r:0:520
tisp_hldc_para_validity_judge tisp_hldc_para_validity_judge v0 r:0:511 r:0:160
tisp_hldc_para_validity_judge tisp_hldc_para_validity_judge v0 r:300:511 r:60:160
tisp_hldc_para_validity_judge tisp_hldc_para_validity_judge v0 r:400:511 r:0:40
tisp_hldc_para_validity_judge tisp_hldc_para_validity_judge v0 u32 u32
