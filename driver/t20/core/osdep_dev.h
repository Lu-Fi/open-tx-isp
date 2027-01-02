/* SPDX-License-Identifier: GPL-2.0 */
/*
 * The parts of the ISP device and of the module start whose form changes with the kernel: media device, stream state of
 * the subdevices, remove(), the platform glue of 7.x.  For the device unit only (docs/DRIVER_LAYOUT.md).
 */
#ifndef TX_ISP_T20_OSDEP_DEV_H
#define TX_ISP_T20_OSDEP_DEV_H

#include <linux/platform_device.h>
#include <media/media-device.h>
#include <media/v4l2-subdev.h>
#include "tx_isp_t20_osdep.h"
#include "tx_isp_t20_bridge.h"

#ifdef TX_ISP_T20_K7

#include <linux/device.h>
#include <jz_proc.h>

/* the v4l2 core warns about starting or stopping a subdev twice */
#define osdep_stream_is(sd, state)	((sd)->s_stream_enabled == !!(state))
#define osdep_stream_can_undo(sd, state)	((sd) && osdep_stream_is(sd, state))

#define media_entity_create_link	media_create_pad_link

static inline void osdep_media_init(struct media_device *mdev, struct device *dev)
{
	mdev->dev = dev;
	media_device_init(mdev);
}
#define osdep_media_cleanup(mdev)	media_device_cleanup(mdev)
/* entity registration takes graph_mutex itself */
#define osdep_graph_lock(mdev)		do { } while (0)
#define osdep_graph_unlock(mdev)	do { } while (0)

/* remove() returns nothing and can be called through sysfs */
#define OSDEP_REMOVE(fn)	static void fn
#define osdep_remove_ptr(fn)	fn
#define osdep_remove_return()	return

/*
 * No board code: the SDK's platform glue (sdk/platform.c) binds the
 * "ingenic,t20-isp" device tree node (interrupt, pinctrl, clocks,
 * ispmem region) and registers the ISP block devices tx-isp binds to.  It
 * goes last, when everything tx-isp's probe can reach is ready.
 */
extern struct platform_driver tx_isp_glue_driver;
static inline int osdep_glue_register(void)
{
	int ret;

	/* the device tree sensor, for the streamer to find (tx_isp_t20_bridge.c) */
	tx_isp_t20_v4l2_sensor_publish();
	ret = platform_driver_register(&tx_isp_glue_driver);
	if (ret)
		tx_isp_t20_v4l2_sensor_unpublish();
	return ret;
}
/* unregisters the block devices: tx-isp unbinds from them first */
#define osdep_glue_unregister()	platform_driver_unregister(&tx_isp_glue_driver)

/* a module, not the vendor kernel, created /proc/jz (openimp #1599) */
#define osdep_proc_cleanup()	jz_proc_cleanup()
/*
 * The ISP block devices are static in this module: the release of the
 * ISP -> sensor device link (queued on device_link_wq when tx-isp
 * unbound) drops their last reference.  Wait for it, or it runs after
 * the module is gone (openimp #1622).
 */
#define osdep_wait_links()	device_link_wait_removal()

#else /* 3.10 */

/* the kernel does not keep the stream state */
#define osdep_stream_is(sd, state)	0
#define osdep_stream_can_undo(sd, state)	1

static int tx_isp_md_link_notify(struct media_pad *source, struct media_pad *sink, u32 flags)
{
	printk("%s[%d] source is %s, sink is %s",__func__,__LINE__,
					source->entity->name, sink->entity->name);
	return 0;
}
static inline void osdep_media_init(struct media_device *mdev, struct device *dev)
{
	mdev->link_notify = tx_isp_md_link_notify;
	mdev->dev = dev;
}
#define osdep_media_cleanup(mdev)	do { } while (0)
#define osdep_graph_lock(mdev)		mutex_lock(&(mdev)->graph_mutex)
#define osdep_graph_unlock(mdev)	mutex_unlock(&(mdev)->graph_mutex)

#define OSDEP_REMOVE(fn)	static int __exit fn
#define osdep_remove_ptr(fn)	__exit_p(fn)
#define osdep_remove_return()	return 0

/* the board code registered the ISP block devices, the kernel has /proc/jz */
#define osdep_glue_register()	0
#define osdep_glue_unregister()	do { } while (0)
#define osdep_proc_cleanup()	do { } while (0)
#define osdep_wait_links()	do { } while (0)

#endif

#endif /* TX_ISP_T20_OSDEP_DEV_H */
