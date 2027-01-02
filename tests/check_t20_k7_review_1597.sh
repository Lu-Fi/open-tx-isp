#!/bin/sh
# check_t20_k7_review_1597.sh [--mutate] [driver/t20]   (Lu-Fi/openimp #1597, #1599, #1602, #1622)
# T20 Linux 7.x port guards (review 2026-12-20, all code in the osdep files, in 7.x-only units or under OSDEP_WAIT_UNLOCKED):
#  #1597 tx_isp_t20_bridge.c: sensor_get/put serialised by one static mutex (two REGISTER_SENSOR
#        ioctls must not both bind), alloc_again tests the active bridge for NULL.
#  #1599 jz_proc_cleanup() (osdep_proc_cleanup) on every K7 init_module error path; LISTEN_BUF waiter woken
#        (complete_all) on stop_streaming and unregister, re-armed on stream-on; the bridge pins
#        the ISP to the sensor client with a device link and reports the module owner it pinned;
#        the 7.x-only units build without -w.
#  #1602 apical_sensor_early_init() takes the core of every probe on 7.x (glue rebind re-probes it).
#  #1622 the device link is managed with DL_FLAG_AUTOREMOVE_CONSUMER (device_link_del() on it
#        only WARNs while the ISP is registered, so put leaves it), and cleanup_module flushes
#        device_link_wq after the glue unregister: the link release drops the last reference of
#        the module's static ISP devices (rmmod oops in device_link_wq on T10 7.4).
# --mutate: every guard must fail on a mutant of the fixed source.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t20}
[ -f "$d/tx_isp_t20_bridge.c" ] || { echo "usage: $0 [--mutate] [driver/t20]" >&2; exit 2; }

# body of a top-level function (from its name at line start / after the type to the first "^}")
body() { awk -v f="$2" 'index($0, f "(") && $0 !~ /;[ \t]*$/ && $0 !~ /^[\/ \t#]/ {p=1} p {print} p && /^}/ {exit}' "$1"; }

check() {
	D=$1; f=0
	V=$D/tx_isp_t20_bridge.c; VI=$D/sdk/source/tx-isp-video-in.c; FC=$D/sdk/source/tx-isp-frame-channel.c
	DV=$D/sdk/tx-isp-device.c; KB=$D/Kbuild; OD=$D/tx_isp_t20_osdep_dev.h; OS=$D/tx_isp_t20_osdep.h
	# the 7.x forms of what init_module / cleanup_module call
	k7=$(awk '/^#ifdef TX_ISP_T20_K7/{p=1} /^#else/{exit} p' $OD)
	for m in 'osdep_glue_unregister() platform_driver_unregister(&tx_isp_glue_driver)' 'osdep_proc_cleanup() jz_proc_cleanup()' 'osdep_wait_links() device_link_wait_removal()'; do
		echo "$k7" | tr '\t' ' ' | grep -qxF "#define $m" || { echo "FAIL 1599/1622: 7.x form is not: $m"; f=1; }
	done
	grep -q '^static DEFINE_MUTEX(tx_isp_t20_v4l2_lock);' $V || { echo "FAIL 1597: no static bridge mutex"; f=1; }
	g=$(body $V tx_isp_t20_v4l2_sensor_get)
	# the lock is taken before the active test, and every return comes after the unlock
	echo "$g" | awk '/mutex_lock\(&tx_isp_t20_v4l2_lock\)/{l=NR} /if \(tx_isp_t20_v4l2_active\)/{a=NR} END{exit !(l && a && l < a)}' ||
		{ echo "FAIL 1597: sensor_get tests the active bridge outside the lock"; f=1; }
	echo "$g" | awk '/mutex_unlock\(&tx_isp_t20_v4l2_lock\)/{u=NR} /return /{r++; last=NR} END{exit !(r == 1 && u && u < last)}' ||
		{ echo "FAIL 1597: sensor_get returns without the unlock"; f=1; }
	p=$(body $V tx_isp_t20_v4l2_sensor_put)
	echo "$p" | awk '/mutex_lock\(&tx_isp_t20_v4l2_lock\)/{l=NR} /tx_isp_t20_v4l2_active, NULL|tx_isp_t20_v4l2_active = NULL/{c=NR} /mutex_unlock\(&tx_isp_t20_v4l2_lock\)/{u=NR} END{exit !(l && c && u && l < c && c < u)}' ||
		{ echo "FAIL 1597: sensor_put clears the active bridge outside the lock"; f=1; }
	a=$(body $V tx_isp_t20_v4l2_alloc_again)
	echo "$a" | grep -q '&tx_isp_t20_v4l2_active->' && { echo "FAIL 1597: alloc_again dereferences the active bridge directly"; f=1; }
	echo "$a" | awk '/if \(!b\)/{n=NR} /&b->core/{c=NR} END{exit !(n && c && n < c)}' ||
		{ echo "FAIL 1597: alloc_again has no NULL test before the bridge use"; f=1; }
	# #1599 device link + owner pinned at bind time
	echo "$g" | grep -q 'device_link_add(isp, &b->core.client->dev' || { echo "FAIL 1599: no ISP->sensor device link"; f=1; }
	echo "$g" | grep -q 'DL_FLAG_AUTOREMOVE_CONSUMER' || { echo "FAIL 1622: device link not removed with the ISP driver"; f=1; }
	echo "$p" | grep -q 'device_link_del' && { echo "FAIL 1622: put deletes the managed device link (WARN, no-op)"; f=1; }
	ex=$(body $DV cleanup_module)
	echo "$ex" | awk '/osdep_glue_unregister\(\)/{u=NR} /tx_isp_exit\(\)/{x=NR} /osdep_wait_links\(\)/{w=NR} END{exit !(u && x && w && u < w && x < w)}' ||
		{ echo "FAIL 1622: module exit does not flush device_link_wq after the ISP devices are gone"; f=1; }
	grep -q 'tx_isp_t20_v4l2_sensor_get(info, v4l2_dev->dev)' $VI || { echo "FAIL 1599: register_sensor does not pass the ISP device"; f=1; }
	ds=$(body $VI tx_isp_video_in_drop_sensor)
	echo "$ds" | awk '/owner = tx_isp_t20_v4l2_sensor_owner\(sd\)/{o=NR} /tx_isp_t20_v4l2_sensor_put\(sd\)/{p=NR} END{exit !(o && p && o < p)}' ||
		{ echo "FAIL 1599: bridge drop reads the owner from the (maybe unbound) driver"; f=1; }
	# #1599 /proc/jz on the init_module error paths: one cleanup per tx_isp_exit() of init_module
	im=$(body $DV init_module)
	ne=$(echo "$im" | grep -c 'tx_isp_exit();'); nj=$(echo "$im" | grep -c 'osdep_proc_cleanup();')
	[ "$ne" -ge 3 ] && [ "$ne" = "$nj" ] || { echo "FAIL 1599: init_module error paths: $ne tx_isp_exit, $nj osdep_proc_cleanup"; f=1; }
	# #1599 LISTEN_BUF waiter
	body $FC frame_channel_vb2_stop_streaming | grep -q 'complete_all(&vdev->comp);' || { echo "FAIL 1599: stop_streaming does not wake LISTEN_BUF"; f=1; }
	body $FC tx_isp_frame_channel_device_unregister | grep -q 'complete_all(&vdev->comp);' || { echo "FAIL 1599: unregister does not wake LISTEN_BUF"; f=1; }
	body $FC frame_channel_vb2_start_streaming | grep -q 'INIT_COMPLETION(vdev->comp);' || { echo "FAIL 1599: stream-on does not re-arm LISTEN_BUF"; f=1; }
	body $FC frame_channel_listen_buffer | grep -q 'ACCESS_ONCE(vdev->comp.done) == UINT_MAX' || { echo "FAIL 1599: LISTEN_BUF reports a wake-up without a frame as a frame"; f=1; }
	# K7-only: the wake-up code sits under the question OSDEP_WAIT_UNLOCKED, which is 0 on 3.10 (3.10 unchanged)
	{ awk '/complete_all\(&vdev->comp\)/{if(l !~ /^\tif \(OSDEP_WAIT_UNLOCKED\)$/)bad=1} {l=$0} END{exit bad}' $FC &&
		body $FC frame_channel_vb2_start_streaming | awk '/INIT_COMPLETION/{if(l !~ /^\tif \(OSDEP_WAIT_UNLOCKED\)$/)bad=1} {l=$0} END{exit bad}' &&
		[ "$(awk '/^#define OSDEP_WAIT_UNLOCKED/{printf "%s ", $3}' $OS)" = "1 0 " ]; } ||
		{ echo "FAIL 1599: LISTEN_BUF wake-up in the 3.10 build"; f=1; }
	# #1602 the core pointer follows every core probe on 7.x (glue rebind re-probes the core)
	SD=$D/tx_isp_t20_sensor_ctrl.c
	# (#1951: the assignment is unconditional for both kernels now = outside every #if; the 7.x-only form still passes)
	body $SD apical_sensor_early_init | awk '/^#ifdef TX_ISP_T20_K7/{k=1} /^#if/{d++} /^#else/{k=0} /^#endif/{d--; k=0} (k || d == 0) && /^\tispcore = core;/{ok=1} END{exit !ok}' ||
		{ echo "FAIL 1602: 7.x keeps the first (maybe freed) core in ispcore"; f=1; }
	# #1599 7.x-only units build with warnings
	grep -q '^CFLAGS_REMOVE_tx_isp_t20_bridge.o += -w$' $KB && grep -q '^CFLAGS_REMOVE_sdk/platform.o += -w$' $KB ||
		{ echo "FAIL 1599: 7.x-only units still build with -w"; f=1; }
	return $f
}

if [ $mut = 0 ]; then
	check "$d" && echo "check_t20_k7_review_1597: OK"; exit $?
fi
check "$d" >/dev/null || { check "$d"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
n=0
mutant() { # $1 file below driver/t20, $2 sed script, $3 name
	n=$((n + 1)); rm -rf "$T/m"; mkdir -p "$T/m"; cp -a "$d/." "$T/m/"
	sed "$2" "$d/$1" > "$T/m/$1"
	cmp -s "$d/$1" "$T/m/$1" && { echo "mutant $n ($3): pattern stale"; exit 1; }
	check "$T/m" >/dev/null && { echo "mutant $n ($3) survived"; exit 1; }
	return 0
}
mutant tx_isp_t20_bridge.c 's/^static DEFINE_MUTEX(tx_isp_t20_v4l2_lock);/static struct mutex tx_isp_t20_v4l2_lock;/' "no mutex"
mutant tx_isp_t20_bridge.c '/^struct v4l2_subdev \*tx_isp_t20_v4l2_sensor_get/,/^}/{/\tmutex_lock(&tx_isp_t20_v4l2_lock);/d}' "get unlocked"
mutant tx_isp_t20_bridge.c '/^struct v4l2_subdev \*tx_isp_t20_v4l2_sensor_get/,/^}/{s/\t\tsd = ERR_PTR(-EBUSY);/\t\treturn ERR_PTR(-EBUSY);/}' "get returns locked"
mutant tx_isp_t20_bridge.c '/^void tx_isp_t20_v4l2_sensor_put/,/^}/{/\tmutex_lock(&tx_isp_t20_v4l2_lock);/d}' "put unlocked"
mutant tx_isp_t20_bridge.c '/tx_isp_t20_v4l2_alloc_again(unsigned/,/^}/{s/if (!b) {/if (0) {/}' "alloc_again no NULL test"
mutant tx_isp_t20_bridge.c 's/b->link = device_link_add(isp, &b->core.client->dev,/b->link = NULL; (isp, \&b->core.client->dev,/' "no device link"
mutant tx_isp_t20_bridge.c 's/\t\t\t\t\t DL_FLAG_AUTOREMOVE_CONSUMER);/\t\t\t\t\t 0);/' "link without autoremove"
mutant tx_isp_t20_bridge.c 's|^\t/\* b->link stays until the ISP unbinds.*|\tif (b->link)\n\t\tdevice_link_del(b->link);|' "put deletes the managed link"
mutant sdk/tx-isp-device.c '/^\tosdep_wait_links();$/d' "no device_link_wq flush"
mutant sdk/tx-isp-device.c '/^void __exit cleanup_module/,/^}/{/^\tosdep_wait_links();$/d;s/^\tframe_channel_dmabuf_resolver_unregister();$/\tosdep_wait_links();\n&/}' "flush before the unregister"
mutant sdk/source/tx-isp-video-in.c 's/\t\towner = tx_isp_t20_v4l2_sensor_owner(sd);//' "owner from the driver"
mutant sdk/source/tx-isp-video-in.c 's/tx_isp_t20_v4l2_sensor_get(info, v4l2_dev->dev)/tx_isp_t20_v4l2_sensor_get(info, NULL)/' "no ISP device"
mutant sdk/tx-isp-device.c '0,/\t\tosdep_proc_cleanup();/{/\t\tosdep_proc_cleanup();/d}' "sinfo error path leaves /proc/jz"
mutant sdk/source/tx-isp-frame-channel.c '/^static int frame_channel_vb2_stop_streaming/,/^}/{/complete_all(&vdev->comp);/d}' "streamoff no wake"
mutant sdk/source/tx-isp-frame-channel.c '/^void tx_isp_frame_channel_device_unregister/,/^}/{/complete_all(&vdev->comp);/d}' "unregister no wake"
mutant sdk/source/tx-isp-frame-channel.c '/^static int frame_channel_vb2_start_streaming/,/^}/{/INIT_COMPLETION(vdev->comp);/d}' "stream-on not re-armed"
mutant sdk/source/tx-isp-frame-channel.c 's/ACCESS_ONCE(vdev->comp.done) == UINT_MAX/0/' "wake-up seen as a frame"
mutant sdk/source/tx-isp-frame-channel.c '0,/^\tif (OSDEP_WAIT_UNLOCKED)$/b;s/^\tif (OSDEP_WAIT_UNLOCKED)$/\tif (1)/' "wake-up in the 3.10 build"
mutant tx_isp_t20_osdep.h 's/^#define OSDEP_WAIT_UNLOCKED\t0/#define OSDEP_WAIT_UNLOCKED\t1/' "3.10 waits unlocked"
mutant tx_isp_t20_osdep_dev.h 's/^#define osdep_wait_links()\tdevice_link_wait_removal()/#define osdep_wait_links()\tdo { } while (0)/' "no flush in the 7.x form"
mutant Kbuild '/^CFLAGS_REMOVE_sdk\/platform.o += -w$/d' "platform unit with -w"
mutant tx_isp_t20_sensor_ctrl.c 's/^\tispcore = core;$/\tif(!ispcore)\n\t\tispcore = core;/' "ispcore set once"
echo "check_t20_k7_review_1597: OK ($n mutants killed)"
