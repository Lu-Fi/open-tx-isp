#!/bin/sh
# t40_sensor_client_1430_host.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1430)
# Host test of the T40 sensor i2c client lifetime against the stock tx-isp-t40.ko (md5 e64d88e9):
# subdev_sensor_ops_ioctl 0x181d0 creates the client on every REGISTER_SENSOR (isp_i2c_new_subdev_board 0x17fb8:
# no driver bound -> unregister + fail), unregisters it when g_chip_ident fails (0x184dc) and on RELEASE_SENSOR
# (case 0x2000001: no entry of that name -> 0, active sensor -> -EINVAL, else private_i2c_unregister_device).
# The register / release functions are cut out of driver/t40/tx_isp_t40_recovered.c and run on host stubs of the
# i2c core (bind = sensor probe captures the subdev, unregister = remove drops it).
# --mutate: every scenario check must fail on each one-line mutation.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t40_sensor_client_1430_host: SKIP (no host cc)"; exit 0; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT

body() { # $1 file, $2 header line prefix: prints from the header to the first "}" / "};" at column 0
	awk -v h="$2" 'index($0, h) == 1 {p=1} p {print} p && /^}/ {exit}' "$1"
}

cut_src() { # $1 source -> stdout: the pieces under test
	grep -E '^static (struct i2c_client \*regtrace_sensor_client|char regtrace_sensor_client_name|int regtrace_sensor_client_adapter)[[;]' "$1"
	body "$1" 'struct regtrace_tx_isp_i2c_board_info {'
	body "$1" 'struct regtrace_tx_isp_sensor_register_info {'
	for h in 'static void regtrace_t40_drop_sensor_client(' 'static bool regtrace_t40_sensor_client_is(' \
		'static long regtrace_tx_isp_sensor_release_ioctl(' 'static long regtrace_tx_isp_sensor_register_ioctl('; do
		b=$(body "$1" "$h"); [ -n "$b" ] || { echo "#error missing $h"; continue; }; echo "$b"
	done
}

cat > "$t/pre.h" <<'EOF'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#define __user
#define KERN_INFO ""
#define KERN_ERR ""
#define KERN_WARNING ""
#define printk(...) ((void)0)
#define EFAULT 14
#define EINVAL 22
#define ENODEV 19
#define I2C_NAME_SIZE 20
#define REGTRACE_TX_SENSOR_CONTROL_INTERFACE_I2C 1
struct i2c_adapter { int nr; };
struct i2c_client { unsigned short addr; char name[I2C_NAME_SIZE]; int bound; };
struct i2c_board_info { char type[I2C_NAME_SIZE]; unsigned short addr; };
#define strlcpy t40h_strlcpy
static size_t strlcpy(char *d, const char *s, size_t n) { size_t l = strlen(s); if (n) { size_t c = l < n - 1 ? l : n - 1; memcpy(d, s, c); d[c] = 0; } return l; }
static unsigned long copy_from_user(void *d, const void *s, unsigned long n) { memcpy(d, s, n); return 0; }
/* i2c core + one loaded sensor module (name sensor_mod) */
static struct i2c_adapter adap[2] = { {0}, {1} };
static void *regtrace_sensor_subdev;
static int sensor_sd;
static const char *sensor_mod;
static int live, created, unregistered, g_fail, streaming;
static struct i2c_client *live_at[128];
static struct i2c_adapter *i2c_get_adapter(int nr) { return nr == 0 || nr == 1 ? &adap[nr] : NULL; }
static void i2c_put_adapter(struct i2c_adapter *a) { (void)a; }
static struct i2c_client *i2c_new_device(struct i2c_adapter *a, const struct i2c_board_info *i)
{
	struct i2c_client *c;
	(void)a;
	if (live_at[i->addr & 127])
		return NULL;                                   /* -EBUSY in the kernel */
	c = calloc(1, sizeof(*c)); c->addr = i->addr; strlcpy(c->name, i->type, sizeof(c->name));
	live_at[i->addr & 127] = c; live++; created++;
	if (sensor_mod && !strcmp(sensor_mod, c->name)) { c->bound = 1; regtrace_sensor_subdev = &sensor_sd; }
	return c;
}
static void i2c_unregister_device(struct i2c_client *c)
{
	if (c->bound && regtrace_sensor_subdev == &sensor_sd)
		regtrace_sensor_subdev = NULL;                 /* sensor remove -> tx_isp_subdev_deinit */
	live_at[c->addr & 127] = NULL; live--; unregistered++; free(c);
}
static struct i2c_client *regtrace_t40_adopt_stale_client(struct i2c_adapter *a, const struct i2c_board_info *i)
{ (void)a; (void)i; return NULL; }
static char regtrace_t40_sensor_reg_name[32];
static const char *regtrace_t40_resolve_bin_path(void) { return ""; }
static int regtrace_sensor_i2c_adapter_fallback = 1;
static int regtrace_sensor_core_initialized = 1;   /* #1818: cleared by the client drop */
static int pipe_session_end_calls;
static void regtrace_t40_pipe_session_end(void) { pipe_session_end_calls++; }   /* #1818: release stops a parked pipe first */
static void regtrace_sync_tx_isp_slots(void) {}
static void regtrace_seed_sensor_register_info(void *p) { (void)p; }
static long regtrace_sensor_call_g_chip_ident(void) { return g_fail ? -EINVAL : 0; }
static bool regtrace_t40_sensor_streaming(void) { return streaming; }
EOF

cat > "$t/main.c" <<'EOF'
static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); fails++; } } while (0)
static struct regtrace_tx_isp_sensor_register_info mk(const char *n, int addr)
{
	struct regtrace_tx_isp_sensor_register_info s;
	memset(&s, 0, sizeof(s)); strlcpy(s.name, n, sizeof(s.name)); s.cbus_type = 1;
	strlcpy(s.i2c.type, n, sizeof(s.i2c.type)); s.i2c.addr = addr; s.i2c.i2c_adapter_id = 0;
	return s;
}
static long reg(struct regtrace_tx_isp_sensor_register_info *s) { return regtrace_tx_isp_sensor_register_ioctl((unsigned long)(uintptr_t)s); }
static long rel(struct regtrace_tx_isp_sensor_register_info *s) { return regtrace_tx_isp_sensor_release_ioctl((unsigned long)(uintptr_t)s); }
int main(void)
{
	struct regtrace_tx_isp_sensor_register_info a = mk("sc830ai", 0x30), b = mk("sc5336", 0x32), o = mk("other", 0x30);

	sensor_mod = "sc830ai";
	CHECK(reg(&a) == 0 && live == 1 && regtrace_sensor_subdev, "S1 register creates the client, sensor bound");
	CHECK(rel(&o) == 0 && live == 1, "S2 release of an unregistered name is a no-op (OEM: no list entry)");
	streaming = 1;
	CHECK(rel(&a) == -EINVAL && live == 1 && regtrace_sensor_subdev, "S3 release of the active sensor -> -EINVAL, kept");
	streaming = 0;
	CHECK(rel(&a) == 0 && live == 0 && !regtrace_sensor_subdev && unregistered == 1, "S4 release unregisters the client");
	CHECK(reg(&a) == 0 && live == 1 && created == 2, "S5 next register creates a new client");
	/* rmmod sensor A (client stays unbound), insmod sensor B at another address, register B */
	regtrace_sensor_subdev = NULL; sensor_mod = "sc5336";
	streaming = 1;
	CHECK(reg(&b) == -EINVAL && live == 1, "S6 another sensor never replaces the client under a running stream");
	streaming = 0;
	CHECK(reg(&b) == 0 && live == 1 && created == 3 && regtrace_sensor_subdev, "S7 another sensor gets its own client");
	CHECK(rel(&a) == 0 && live == 1, "S8 releasing the old name keeps the new sensor");
	CHECK(rel(&b) == 0 && live == 0, "S9 release of the new sensor");
	g_fail = 1;
	CHECK(reg(&b) == -EINVAL && live == 0 && !regtrace_sensor_subdev, "S10 g_chip_ident failure unregisters the client");
	g_fail = 0; sensor_mod = NULL;
	CHECK(reg(&b) == -ENODEV && live == 0, "S11 no sensor driver bound -> unregister + fail");
	sensor_mod = "sc5336";
	CHECK(reg(&b) == 0 && reg(&b) == 0 && live == 1, "S12 same sensor registers again on its client");
	{ struct regtrace_tx_isp_sensor_register_info b2 = mk("sc5336", 0x33); int c0 = created;
	  CHECK(reg(&b2) == 0 && live == 1 && created == c0 + 1 && !live_at[0x32], "S13 same driver at another address gets its own client"); }
	{ struct regtrace_tx_isp_sensor_register_info b3 = mk("sc5336", 0x33); int c0 = created;
	  b3.i2c.i2c_adapter_id = 1;
	  CHECK(reg(&b3) == 0 && live == 1 && created == c0 + 1, "S14 same sensor on another adapter gets its own client"); }
	if (fails) return 1;
	printf("ok\n");
	return 0;
}
EOF

run() { # $1 source file -> 0 pass
	{ echo '#include "pre.h"'; cut_src "$1"; cat "$t/main.c"; } > "$t/x.c"
	$CC -std=gnu99 -w -I"$t" -o "$t/x" "$t/x.c" 2>"$t/cc.err" || { head -5 "$t/cc.err"; return 1; }
	"$t/x" || return 1
	# dispatch + module exit
	grep -q 'if (cmd == 0x80645406) {' "$1" && grep -q 'ret = regtrace_tx_isp_sensor_release_ioctl(arg);' "$1" ||
		{ echo "FAIL RELEASE_SENSOR 0x80645406 is not routed to regtrace_tx_isp_sensor_release_ioctl"; return 1; }
	body "$1" 'void tx_isp_t40_core_exit(void)' | grep -q 'regtrace_t40_drop_sensor_client("module exit");' ||
		{ echo "FAIL module exit does not release the sensor client"; return 1; }
	return 0
}

run "$f" > "$t/out" 2>&1 || { cat "$t/out"; echo "t40_sensor_client_1430_host: FAIL"; exit 1; }
echo "t40_sensor_client_1430_host: unmodified source passes"
[ $mut = 1 ] || exit 0

n=0; k=0
while IFS='|' read -r from to; do
	[ -n "$from" ] || continue
	n=$((n + 1))
	grep -qF -- "$from" "$f" || { echo "mutant $n: pattern not found: $from"; exit 1; }
	awk -v a="$from" -v b="$to" '!done && (i = index($0, a)) { $0 = substr($0, 1, i - 1) b substr($0, i + length(a)); done = 1 } {print}' "$f" > "$t/m.c"
	if run "$t/m.c" > "$t/mout" 2>&1; then echo "mutant $n SURVIVED: $from"; else k=$((k + 1)); fi
done <<'EOF'
regtrace_t40_drop_sensor_client("another sensor registers");|;
regtrace_t40_drop_sensor_client("release sensor");|;
regtrace_t40_drop_sensor_client("g_chip_ident failed");|;
regtrace_t40_drop_sensor_client("no sensor driver bound");|;
regtrace_t40_drop_sensor_client("module exit");|;
    if (regtrace_t40_sensor_streaming()) {|    if (0) {
        if (regtrace_t40_sensor_streaming()) {|        if (0) {
    return client->addr == addr &&|    return 1 &&
regtrace_sensor_client_adapter == adapter_id &&|1 &&
    strlcpy(regtrace_sensor_client_name, sensor_info.name|    strlcpy(regtrace_t40_sensor_reg_name, sensor_info.name
    if (cmd == 0x80645406) {|    if (cmd == 0x80645407) {
EOF
echo "t40_sensor_client_1430_host: $k/$n mutants killed"
[ $k = $n ] || exit 1
exit 0
