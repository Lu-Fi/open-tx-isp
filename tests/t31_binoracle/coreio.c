/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "coreio": ispcore_core_ops_ioctl (driver/t31/tx_isp_core.c, extracted) vs the vendor
 * module 0x6690c (openimp #1763).  The subdev ops callbacks are fn: stubs recorded as CALLS. */
#include <stdint.h>
#include <stddef.h>
#define ENODEV 19
#define ENOIOCTLCMD 515
#define TX_ISP_ENTITY_ENUM_MAX_DEPTH 16
#define TX_ISP_EVENT_SUBDEV_INIT 0x1000000
#define TX_ISP_EVENT_SYNC_SENSOR_ATTR 0x1000001
static inline void pr_err(const char *f, ...) { (void)f; }
struct tx_isp_subdev;
struct tx_isp_subdev_core_ops { void *g_chip_ident; int (*init)(struct tx_isp_subdev *sd, int on); };
struct tx_isp_subdev_sensor_ops { void *release_all_sensor; int (*sync_sensor_attr)(struct tx_isp_subdev *sd, void *arg); };
struct tx_isp_subdev_ops { struct tx_isp_subdev_core_ops *core; void *video, *pad; struct tx_isp_subdev_sensor_ops *sensor; };
struct tx_isp_module { uint8_t head[0x38]; struct tx_isp_module *submods[16]; };
struct tx_isp_subdev { struct tx_isp_module module; uint8_t mid[0xc4 - sizeof(struct tx_isp_module)];
	const struct tx_isp_subdev_ops *ops; };
_Static_assert(offsetof(struct tx_isp_subdev, ops) == 0xc4, "ops at 0xc4 like the stock subdev");
#include "t31_extract.h"
int bo_core_ioctl(void *sd, unsigned int cmd, void *arg) { return ispcore_core_ops_ioctl(sd, cmd, arg); }
