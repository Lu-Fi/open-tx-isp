/*
 * TX ISP Hardware Reset Implementation
 * Based on reference driver private_reset_tx_isp_module function
 * 
 * This provides the critical hardware reset sequence that must be
 * performed before ISP core initialization to ensure proper startup.
 */

#include <linux/delay.h>
#include <linux/io.h>
#include "tx_isp_core.h"
#include "tx_isp_debug.h"

/* Hardware reset control register */
#define TX_ISP_RESET_REG        0xb00000c4

/* Reset control bits */
#define TX_ISP_RESET_TRIGGER    0x200000  /* Bit 21: Trigger reset */
#define TX_ISP_RESET_READY      0x100000  /* Bit 20: Hardware ready flag */
#define TX_ISP_RESET_COMPLETE   0x400000  /* Bit 22: Complete reset */

/* Reset timeout (500 iterations * 2ms = 1 second) */
#define TX_ISP_RESET_TIMEOUT    500
#define TX_ISP_RESET_DELAY_MS   2


/**
 * tx_isp_check_reset_status - Check current hardware reset status
 * 
 * Returns the current value of the reset control register for debugging
 */
#line 56
EXPORT_SYMBOL_GPL(tx_isp_check_reset_status);
