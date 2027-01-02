/* Origin: the ISP core of the Ingenic SDK (tx-isp-core.c, tx-isp-core-tuning.c), cut into themes, changed for this driver. */
/* The ISP core of the SDK as one compile unit: the themes call each other like static functions (size).  Kbuild: TX_ISP_ONE_UNIT */
#define TX_ISP_ONE_UNIT
#include "module.c"
#include "ae.c"
#include "af.c"
#include "awb.c"
#include "chan.c"
#include "color.c"
#include "debug.c"
#include "iqbin.c"
#include "irq.c"
#include "noise.c"
#include "raw.c"
#include "tone.c"
#include "tunctl.c"
