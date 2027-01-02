#!/bin/sh
# check_gamma_plus_apical_1337.sh [repo]   (Lu-Fi/openimp#1337, oimp_gamma_plus on T10 / T20 / T30)
# Default must stay the vendor gamma LUT on the Apical SoCs: all strengths 255 in the shared init, the writers fall back to
# the vendor table when the core returns NULL, the EV hook sits in ae_calculate_exposure, a user curve fixes the gamma,
# only the linear WDR mode is transformed, T10 builds the T20 firmware file.
R=${1:-$(dirname "$0")/..}; fail=0
chk() { grep -q -- "$2" "$R/$1" || { echo "FAIL $1: missing: $2"; fail=1; }; }
H=driver/common/tx_isp_gamma_plus_apical.h
chk $H 'return tx_isp_gamma_plus_lut(st, lut, 0, wdr_mode == 0, buf);'
chk $H 'if (!lut || len != TX_ISP_GAMMA_PLUS_APICAL_LEN)'
T20=tests/t20_fw/build/onefile.c; "$R/tests/t20_fw/onefile.sh" > /dev/null; T30=driver/t30/tx_isp_t30_recovered.c; U30=driver/t30/tx_isp_t30_gamma_plus.c
chk $T20 'static unsigned int t20_gamma_ev_str\[TX_ISP_GAMMA_PLUS_KNOTS\] = TX_ISP_GAMMA_PLUS_STR_INIT;'
chk $T20 't20_gamma_plus_lut(lut_ptr, lut_len, mode, gamma_plus);'
chk $T20 'return tx_isp_gamma_plus_apical_lut(&t20_gamma_plus_st, lut, len, wdr_mode, buf);'
chk $T20 't20_gamma_plus_hook(exposure_log2, t20_wdr_mode(isp));'
chk $T20 'tx_isp_gamma_plus_fix(&t20_gamma_plus_st);'
chk driver/t20/tx_isp_t20_core_tone.c 't20_gamma_plus_fix();'
chk driver/t10/tx_isp_t10_fw.c '#include "../t20/tx_isp_t20_fw.c"'
chk driver/t20/tx_isp_t20_fw.c '#include "tx_isp_t20_tone.c"'
chk $U30 'static unsigned int t30_gamma_ev_str\[TX_ISP_GAMMA_PLUS_KNOTS\] = TX_ISP_GAMMA_PLUS_STR_INIT;'
chk $U30 'tx_isp_gamma_plus_fix(&t30_gamma_plus_st);'
chk $T30 't30_gamma_plus_lut(gamma, len, mode, gamma_plus);'
chk $T30 't30_gamma_plus_write(\*(uint8_t \*)(ctx + T30_ISPC_WDR_MODE));'
chk $T30 't30_gamma_plus_fix();'
chk driver/t30/Kbuild 'tx_isp_t30_gamma_plus.o'
gcc -O1 -Wall -Wextra -Werror -fsyntax-only -x c "$R/$H" || fail=1
[ $fail = 0 ] && echo "check_gamma_plus_apical_1337: PASS" || { echo "check_gamma_plus_apical_1337: FAIL"; exit 1; }
