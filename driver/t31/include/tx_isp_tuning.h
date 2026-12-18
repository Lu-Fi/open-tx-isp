#ifndef __TX_ISP_TUNING_H__
#define __TX_ISP_TUNING_H__

#include <linux/fs.h>
#include <linux/errno.h>
#include <linux/err.h>

#include "tx_isp_common.h"

int isp_core_tunning_unlocked_ioctl(struct file *file, unsigned int cmd, void __user *arg);
int isp_core_tuning_release(struct tx_isp_dev *dev);
int isp_m0_chardev_release(struct inode *inode, struct file *file);
int tisp_code_tuning_open(struct inode *inode, struct file *file);
int tisp_code_create_tuning_node(void);
int tisp_code_destroy_tuning_node(void);
int tisp_dmsc_reprogram_sensor_cfa(void);
int tiziano_awb_stream_start_refresh(void);
int tx_isp_tuning_notify(struct tx_isp_dev *dev, uint32_t event);
int tisp_s_wdr_en(int enable);

/* AE histogram block, 0x42c bytes (tisp_ae_hist, tisp_ae_hist_last, GetAeHist payload). */
struct t31_ae_hist_block {
	uint32_t bin[256];	/* +0x000: 256-bin luma histogram */
	uint32_t bucket[5];	/* +0x400: bucket shares, sum 0xffff */
	uint32_t edge[4];	/* +0x414: SetAeHist bucket edges */
	uint32_t node[2];	/* +0x424: SetAeHist node values */
};

/* Custom-AE frame info copied to user space by tx_isp_get_ae_algo_handle, 0x7d8 bytes. */
struct t31_ae_algo_info {
	uint8_t header[8];	/* +0x000: kept, set by the caller */
	uint32_t zone_y[225];	/* +0x008: 15x15 AE zone luma */
	uint32_t hist[256];	/* +0x38c: histogram bins */
	uint8_t edge[4];	/* +0x78c: bucket edges, low byte */
	uint8_t bucket[10];	/* +0x790: bucket shares, five u16 little endian */
	uint8_t node[2];	/* +0x79a: node values, low byte */
	uint8_t pad[4];		/* +0x79c */
	uint32_t ae_attr[8];	/* +0x7a0: selected tisp_get_ae_attr words */
	uint32_t wdr_mode;	/* +0x7c0 */
	uint32_t dg_low;	/* +0x7c4 */
	uint32_t dg_high;	/* +0x7c8 */
	uint32_t it_max;	/* +0x7cc */
	uint32_t it;		/* +0x7d0 */
	uint32_t again;		/* +0x7d4 */
};

#endif //__TX_ISP_TUNING_H__
