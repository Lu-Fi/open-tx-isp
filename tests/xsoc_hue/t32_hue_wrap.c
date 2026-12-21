#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_bcsh.h"
void hue_wrap(u32 h, const int *ccm, const int *m1, const int *m2, int *out) { t32_bcsh_hue(h, ccm, m1, m2, out); }
