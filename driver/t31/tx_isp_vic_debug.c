/*
 * TX ISP VIC Debug and MIPI PHY Configuration
 * 
 * This file implements the missing MIPI PHY configuration and VIC debugging
 * functionality based on Binary Ninja decompilation of the reference driver.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/string.h>
#include <linux/mm.h>
#include <linux/vmalloc.h>
#include <linux/slab.h>
#include <linux/init.h>
#include <linux/fb.h>
#include <linux/gpio.h>
#include <linux/delay.h>
#include <linux/uaccess.h>
#include <linux/clk.h>
#include <linux/dma-mapping.h>
#include <linux/platform_device.h>
#include <linux/mutex.h>
#include <linux/wait.h>
#include <linux/spinlock.h>
#include <linux/mm.h>
#include <linux/highmem.h>
#include <linux/miscdevice.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/interrupt.h>

#include "include/tx_isp.h"
#include "include/tx_isp_core.h"
#include "include/tx_isp_vic.h"
#include "include/tx_isp_csi.h"
#include "include/tx_isp_debug.h"

/* Global variables for VIC error tracking - EXACT Binary Ninja implementation */
static uint32_t vic_err = 0;
static uint32_t data_b299c = 0;  /* frame asfifo ovf counter */
static uint32_t data_b29a0 = 0;  /* general error counter */
static uint32_t data_b2974 = 0;  /* ver err ch0 counter */
static uint32_t data_b2978 = 0;  /* hvf err counter */
static uint32_t data_b297c = 0;  /* dvp hcomp err counter */
static uint32_t data_b2980 = 0;  /* dma syfifo ovf counter */
static uint32_t data_b2984 = 0;  /* control limit err counter */
static uint32_t data_b2988 = 0;  /* image syfifo ovf counter */
static uint32_t data_b298c = 0;  /* mipi fid asfifo ovf counter */
static uint32_t data_b2990 = 0;  /* mipi ch0 hcomp err counter */
static uint32_t data_b2994 = 0;  /* mipi ch0 vcomp err counter */
static uint32_t data_b2998 = 0;  /* dma chid ovf counter */
extern uint32_t vic_start_ok;  /* Global VIC interrupt enable flag declaration */

/* GPIO switch state for frame done processing */
static uint32_t gpio_switch_state = 0;
static uint8_t gpio_info[20] = {0xff}; /* GPIO configuration array */

/* vic_mdma_irq_function is now in tx_isp_vic.c (single canonical definition) */

/**
 * tx_isp_vic_start_streaming - Start VIC streaming with proper initialization
 * This function addresses the "control limit err" by ensuring proper VIC setup
 */
#line 124
EXPORT_SYMBOL(tx_isp_vic_start_streaming);

/**
 * tx_isp_vic_stop_streaming - Stop VIC streaming
 */
#line 162
EXPORT_SYMBOL(tx_isp_vic_stop_streaming);

/**
 * tx_isp_mipi_phy_status_check - Check MIPI PHY lane status
 * This function provides the missing MIPI lane debugging capability
 */
#line 236
EXPORT_SYMBOL(tx_isp_mipi_phy_status_check);

/* VIC register-bank offsets read by the debug dump below. */
#define VIC_DBG_CTRL       0x00
#define VIC_DBG_STATUS     0x04
#define VIC_DBG_CONFIG     0x0c
#define VIC_DBG_SIZE       0x10
#define VIC_DBG_STRIDE     0x14
#define VIC_DBG_INT_EN     0x1e0
#define VIC_DBG_INT_MASK   0x1e8
#define VIC_DBG_INT_STAT   0x1f0
#define VIC_DBG_BUFFER0    0x380
#define VIC_DBG_BUFFER1    0x384
#define VIC_DBG_BUFFER2    0x388

/**
 * tx_isp_vic_register_dump - Dump VIC registers for debugging
 */
#line 279
EXPORT_SYMBOL(tx_isp_vic_register_dump);

/**
 * tx_isp_debug_frame_capture_status - Check frame capture status
 */
#line 334
EXPORT_SYMBOL(tx_isp_debug_frame_capture_status);
