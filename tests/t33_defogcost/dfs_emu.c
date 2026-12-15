/* openimp #1322: our t32_defog_soft (driver/t32/tx_isp_t32_defogs.h) as a mipsel object for tools/ko_emu/prof_t33_defog.py */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_defogs.h"
void emu_soft(struct t32_defog_par *p);
void emu_soft(struct t32_defog_par *p) { t32_defog_soft(p); }
