#!/bin/sh
# check_t21_params_539.sh [--mutate]   (openimp #539, #1979, #1989: T21 tuning table entries of the de-lift chain)
#  - tisp_clm_param_array_set, tisp_defog_param_array_get: accepted ids against stock (tests/t21pa_{clmset,defogget}.spec),
#    their refused ids against stock (oracle_t21_param_refuse.py: return value and rendered log line)
#  - t21_tuning_ctl_s: the sensor fps word with denominator 0 is refused, others are handed on (oracle_t21_cov_539.py)
# --mutate: every single-instruction mutant inside these functions must fail (oracle_t21_cov_539.py --mutate).
# Inputs: T21_OEM_KO, T21_RECOVERED_O, T21_RECOVERED_NOINL_O, python3 unicorn + pyelftools; else SKIP.
N=check_t21_params_539; SET=params; SPECS="t21pa_clmset t21pa_defogget"
. "$(dirname "$0")/t21_cov_539.inc.sh"
