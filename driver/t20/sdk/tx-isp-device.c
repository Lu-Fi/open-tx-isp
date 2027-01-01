#include <linux/module.h>

#include <tx_isp/tx_isp_sinfo.h>
#include "../tx_isp_t20_osdep_video.h"

/*
 * The vendor T20 source only registers the platform driver.  The recovered
 * T21/T23 drivers and the open T31 driver also initialize the shared sensor
 * registry before a sensor module can call the exported tx_isp_sinfo_* ABI.
 * Suppress the vendor module aliases and give T20 the same lifecycle here.
 */
#undef module_init
#undef module_exit
#define module_init(fn)
#define module_exit(fn)

#include "source/tx-isp-device.c"

#ifdef TX_ISP_T20_K7
#include <jz_proc.h>
#include "../tx_isp_t20_bridge.h"

/*
 * Linux 7.x has no board code: the SDK's platform glue (sdk/platform.c)
 * binds the "ingenic,t20-isp" device tree node (interrupt, pinctrl, clocks,
 * ispmem region) and registers the ISP block devices tx-isp binds to.  It
 * goes last, when everything tx-isp's probe can reach is ready.
 */
extern struct platform_driver tx_isp_glue_driver;
#endif

int __init init_module(void)
{
	int ret;

	ret = tx_isp_init();
	if (ret)
		return ret;

	ret = tx_isp_sinfo_init();
	if (ret) {
		tx_isp_exit();
#ifdef TX_ISP_T20_K7
		/* the sinfo may have created /proc/jz (openimp #1599) */
		jz_proc_cleanup();
#endif
		return ret;
	}

	ret = frame_channel_dmabuf_resolver_register();
	if (ret) {
		tx_isp_sinfo_exit();
		tx_isp_exit();
#ifdef TX_ISP_T20_K7
		jz_proc_cleanup();
#endif
	}
#ifdef TX_ISP_T20_K7
	if (!ret) {
		/* the device tree sensor, for the streamer to find (tx_isp_t20_bridge.c) */
		tx_isp_t20_v4l2_sensor_publish();
		ret = platform_driver_register(&tx_isp_glue_driver);
		if (ret) {
			tx_isp_t20_v4l2_sensor_unpublish();
			frame_channel_dmabuf_resolver_unregister();
			tx_isp_sinfo_exit();
			tx_isp_exit();
			jz_proc_cleanup();
		}
	}
#endif

	return ret;
}

void __exit cleanup_module(void)
{
	frame_channel_dmabuf_resolver_unregister();
#ifdef TX_ISP_T20_K7
	tx_isp_t20_v4l2_sensor_unpublish();
#endif
	tx_isp_sinfo_exit();
#ifdef TX_ISP_T20_K7
	/* unregisters the block devices: tx-isp unbinds from them first */
	platform_driver_unregister(&tx_isp_glue_driver);
#endif
	tx_isp_exit();
#ifdef TX_ISP_T20_K7
	/* a module, not the vendor kernel, created /proc/jz */
	jz_proc_cleanup();
	/*
	 * The ISP block devices are static in this module: the release of the
	 * ISP -> sensor device link (queued on device_link_wq when tx-isp
	 * unbound) drops their last reference.  Wait for it, or it runs after
	 * the module is gone (openimp #1622).
	 */
	device_link_wait_removal();
#endif
}
