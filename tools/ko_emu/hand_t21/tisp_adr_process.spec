tisp_adr_process tisp_adr_process v0
# hand state spec (openimp #2605): stock 0x275c8 = tiziano_adr_algorithm, then 163 register writes from six objects. The
# generated spec ran the whole algorithm on random words (time limit, UNGEN) or met a random t21_adr_skip. t21_adr_skip = 0
# is every picture after the start of a kept session; the left-out calls and the real algorithm: tests/t21_adr_start_2605_check.sh
CALLS tiziano_adr_algorithm|L_tiziano_adr_algorithm:0 system_reg_write:2
KEEPV1
SETO t21_adr_skip 0
GLOBAL map_kneepoint_y map_kneepoint_y 880
GLOBAL min_kneepoint_y min_kneepoint_y 44
GLOBAL ctc_kneepoint_x ctc_kneepoint_x 16
GLOBAL ctc_kneepoint_mux ctc_kneepoint_mux 16
GLOBAL contrast_w_distance contrast_w_distance 128
GLOBAL param_adr_ct_par_array param_adr_ct_par_array 32
