#!/bin/sh
# check_t31_core_reinit_2599.sh [--mutate] [driver/t31]   (openimp #2599)
# The T31 core stays initialised between sessions (#2006).  Host run of tx_isp_core_init_stale and
# tx_isp_ispcore_activate_module_complete with stubs: a new picture size, WDR mode or sensor (tuning bin) deinits and inits
# the core once, before the sensor stream; the same sensor, a new Bayer order (written per stream) or a running stream do not.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}; n=check_t31_core_reinit_2599
[ -f "$d/tx_isp_core.c" ] || { echo "$n: $d missing" >&2; exit 2; }
t=$(mktemp -d) || exit 2
trap 'rm -rf "$t"' EXIT
cat > "$t/pre.h" <<'M'
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#define EINVAL 22
#define ENOIOCTLCMD 515
#define pr_info(...) ((void)0)
#define pr_warn(...) ((void)0)
#define pr_notice(...) ((void)0)
#define TX_ISP_MODULE_RUNNING 4
typedef uint32_t u32;
struct tx_isp_subdev { int x; };
struct tx_isp_csi_device { struct tx_isp_subdev sd; };
struct tx_isp_vic_device { int x; };
#define TX_SENSOR_DATA_TYPE_LINEAR 0
struct tx_isp_sensor_attribute { int data_type; };
struct tx_isp_sensor { u32 w, h, code; struct { struct tx_isp_sensor_attribute *attr; } video; };
struct tx_isp_dev { void *vic_dev, *csi_dev; int state, vin_state; struct tx_isp_sensor *sensor; char sensor_name[32];
	u32 sensor_width, sensor_height; int wdr_mode; };
static struct tx_isp_dev dev, *ourISPdev = &dev;
static bool tisp_initialized; static char tisp_init_name[32]; static uint8_t tispinfo[0x74]; static uint32_t data_b2f34;
static bool tx_isp_uapi_sensor_streaming, tx_isp_uapi_links_streaming;
static u32 r804; static char L[64];
static u32 system_reg_read(u32 r) { return r == 0x804 ? r804 : 0; }
static int tx_isp_sensor_active_dimensions(struct tx_isp_sensor *s, u32 *w, u32 *h) { if (!s->w) return -EINVAL; *w = s->w; *h = s->h; return 0; }
static void tisp_s_wdr_en(int on) { strcat(L, on ? "?" : "l"); r804 = on ? 0x10 : 0x1c; }
static struct tx_isp_subdev core;
static struct tx_isp_subdev *tx_isp_get_core_subdev(struct tx_isp_dev *i) { (void)i; return &core; }
static int ispcore_activate_module(struct tx_isp_dev *i) { strcat(L, "A"); i->state = 2; return 0; }
static int tx_isp_core_prepare_prestream(struct tx_isp_dev *i, const char *o) { (void)i; (void)o; strcat(L, "p"); return 0; }
static int csi_core_ops_init(struct tx_isp_subdev *s, int on) { (void)s; strcat(L, on ? "c" : "?"); return 0; }
static void tisp_init_again(void) { strcat(L, "g"); }
static int fail_init;	/* openimp #2609 */
static int ispcore_core_ops_init(struct tx_isp_subdev *s, int on)
{
	(void)s;
	strcat(L, on ? "I" : "D");
	if (!on) { dev.state = 2; tisp_initialized = false; return 0; }
	if (dev.state != 2 || tisp_initialized) return -EINVAL;
	if (fail_init) { fail_init--; return -12; }
	memcpy(tispinfo, &dev.sensor->w, 4); data_b2f34 = dev.sensor->h; r804 = dev.wdr_mode ? 0x10 : 0x1c;
	strcpy(tisp_init_name, dev.sensor_name); tisp_initialized = true; dev.state = 3;
	return 0;
}
M
cat > "$t/main.c" <<'M'
static int fails;
static void run(const char *want, const char *what)
{
	int rc;
	L[0] = 0; rc = tx_isp_ispcore_activate_module_complete(&dev);
	if (rc || strcmp(L, want)) { printf("  FAIL %s: got '%s' rc %d, want '%s'\n", what, L, rc, want); fails++; }
}
int main(void)
{
	static struct tx_isp_csi_device csi; static struct tx_isp_vic_device vic;
	static struct tx_isp_sensor_attribute at;
	static struct tx_isp_sensor a = { 2560, 1440, 0x3007, { &at } };
	int st = dev.state;

	dev.vic_dev = &vic; dev.csi_dev = &csi; dev.state = 1; dev.sensor = &a; strcpy(dev.sensor_name, "sc4336p"); (void)st;
	run("ApIc", "first session"); run("", "same sensor");
	a.code = 0x300e; run("", "Bayer order");
	a.w = 1920; run("DpIgc", "width"); run("", "after width");
	a.h = 1080; run("DpIgc", "height"); run("", "after height");
	strcpy(dev.sensor_name, "sc2336"); run("DpIgc", "other sensor"); run("", "after sensor");
	dev.wdr_mode = 1; run("", "WDR on, linear sensor"); at.data_type = 1; run("DpIgc", "WDR on"); run("", "after WDR on");
	at.data_type = 0; run("", "WDR stays"); at.data_type = 1;
	dev.wdr_mode = 0; run("lDpIgc", "WDR off"); run("", "after WDR off");
	r804 = 0x10; dev.wdr_mode = 1; run("", "WDR switched during the stream"); dev.wdr_mode = 0; run("lDpIgc", "next session linear");
	a.w = 2560;
	tx_isp_uapi_sensor_streaming = true; run("", "sensor streams"); tx_isp_uapi_sensor_streaming = false;
	tx_isp_uapi_links_streaming = true; run("", "links stream"); tx_isp_uapi_links_streaming = false;
	dev.vin_state = TX_ISP_MODULE_RUNNING; run("", "VIN runs"); dev.vin_state = 3;
	dev.state = 4; run("", "core runs");
#ifdef STALE
	if (tx_isp_core_init_stale(&dev)) { printf("  FAIL stale in state 4\n"); fails++; }
#endif
	dev.state = 3;
	a.w = 1280; fail_init = 2;	/* the second init fails: the retry still has to run tisp_init_again */
	for (st = 0; st < 2; st++)
		if (tx_isp_ispcore_activate_module_complete(&dev) != -12 || strchr(L, 'g')) { printf("  FAIL failed init %d: '%s'\n", st, L); fails++; }
	run("pIgc", "retry after a failed second init"); run("", "after the retry");
	dev.state = 1; tisp_initialized = false; run("ApIc", "first init again: no old flag");
	a.w = 0; run("", "no geometry"); a.w = 2560;
	run("DpIgc", "stopped"); run("", "after stop");
	return fails != 0;
}
M
build() {	# $1 = dir, $2 = name
	{
		grep -q "END tx_isp_core_init_stale" "$1/tx_isp_core.c" && echo "#define STALE"
		cat "$t/pre.h"
		awk '/^\/\* BEGIN tx_isp_core_init_stale/{p=1} p{print} /^\/\* END tx_isp_core_init_stale/{exit}' "$1/tx_isp_core.c"
		awk '$0 == "static int tx_isp_ispcore_activate_module_complete(struct tx_isp_dev *isp_dev)"{p=1} p{print} p&&/^}/{exit}' "$1/tx_isp_module.c"
		cat "$t/main.c"
	} > "$t/$2.c"
	${HOSTCC:-cc} -O1 -w -o "$t/$2" "$t/$2.c" || return 2
	timeout 60 "$t/$2" || return 1
	# the key is stored after a successful tisp_init, and the second init drops the state of the last session
	awk '/^                ret = tisp_init\(/{p=1} p{print} p&&/^            }/{exit}' "$1/tx_isp_core.c" |
		grep -q 'strlcpy(tisp_init_name, isp_dev->sensor_name' || { echo "  tisp_init_name is not stored"; return 1; }
	fn=$(awk '/^void tisp_init_again\(void\)/{p=1} p{print} p&&/^}/{exit}' "$1/tx_isp_tuning.c")
	for x in 't31_ae_start.armed = 0;' 't31_expo_it = ~0u;' 'dn_pending = TX_ISP_DAYNIGHT_SWITCH;'; do
		case "$fn" in *"$x"*) ;; *) echo "  tisp_init_again: no $x"; return 1;; esac
	done
}
build "$d" real || { echo "$n: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$n: ok"; exit 0; }
k=0
for m in 'core|s/return width != init_width ||/return/' 'core|s/ height != data_b2f34 ||//' 'core|s/ wdr != hw_wdr ||/ 0 ||/' 'core|s/(hw_wdr || (isp_dev->sensor/((isp_dev->sensor/' 'core|s/data_type != TX_SENSOR_DATA_TYPE_LINEAR/data_type != 99/' 'module|s/^            tisp_s_wdr_en(0);   .*/            ;/' \
	'core|s/strncmp(tisp_init_name, isp_dev->sensor_name, sizeof(tisp_init_name) - 1);/0;/' 'core|s/isp_dev->state != 3 ||/0 ||/' \
	'core|s/hw_wdr = !(system_reg_read(0x804) \& 0xc);/hw_wdr = false;/' \
	'module|s/(tx_isp_uapi_sensor_streaming || tx_isp/(tx_isp/' 'module|s/ tx_isp_uapi_links_streaming ||$//' \
	'module|s/isp_dev->vin_state == TX_ISP_MODULE_RUNNING || !tx/!tx/' 'module|s/^        ispcore_core_ops_init(core_sd, 0); .*//' \
	'module|s/^        tisp_init_again();/        ;/' 'module|s/^    static bool again;.*/    bool again = false;/' 'module|s/^        again = false;$//' 'core|/^                strlcpy(tisp_init_name/d' 'tuning|s/^	t31_expo_it = ~0u;.*//'; do
	k=$((k + 1)); rm -rf "$t/m"; mkdir "$t/m"; cp "$d/tx_isp_core.c" "$d/tx_isp_module.c" "$d/tx_isp_tuning.c" "$t/m/"
	g=tx_isp_${m%%|*}.c; sed "${m#*|}" "$d/$g" > "$t/m/$g"
	cmp -s "$d/$g" "$t/m/$g" && { echo "$n: mutant $k did not apply"; exit 1; }
	build "$t/m" "m$k" > /dev/null 2>&1 && { echo "$n: mutant $k survived"; exit 1; }
done
echo "$n: ok ($k mutants die)"
