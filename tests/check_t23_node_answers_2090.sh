#!/bin/sh
# check_t23_node_answers_2090.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2090)
# /dev/tx-isp: REGISTER_SENSOR / DEL_SENSOR read the sensor name, S_INPUT selects, the default bin path is kept and given
# back; /dev/isp-m0 refuses unknown commands; /dev/framechanN SET_FMT refuses what stock refuses.  Host model of the
# functions with a two-driver sensor registry, the SET_FMT test compiled from the source line, source guard of the routes.
N=check_t23_node_answers_2090
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-$(dirname "$0")/../driver/t23}; C=$D/tx_isp_t23_core.c
[ -r "$C" ] || { echo "$N: driver/t23 not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v f="$2" 'index($0, f) == 1 && !p {b=""; q=1} q{b=b $0 "\n"} q&&/;$/{q=0} q&&/^{$/{p=1; q=0; printf "%s", b; next} p{print} p&&/^}/{exit}' "$1"; }
has() { grep -qF "$1" "$W/b" || { echo "$2"; return 1; }; }
run() {
	body "$1" 'static long regtrace_tx_isp_ioctl_body(' | tr -s ' \n' ' ' > "$W/b"
	has 'cmd == REGTRACE_T23_REGISTER_SENSOR_ALT) return t23_sensor_record_ioctl(true, arg);' "REGISTER_SENSOR not routed" || return 1
	has 'cmd == REGTRACE_T23_DEL_SENSOR_ALT) return t23_sensor_record_ioctl(false, arg);' "DEL_SENSOR not routed" || return 1
	has 'if (cmd == T23_VIDIOC_S_INPUT) return t23_sensor_input_ioctl(arg);' "S_INPUT not routed" || return 1
	has 'return t23_bin_path_ioctl(cmd == T23_SET_DEFAULT_BIN_PATH, arg);' "bin path not routed" || return 1
	for df in 'T23_VIDIOC_S_INPUT 0xc0045627U' 'T23_SET_DEFAULT_BIN_PATH 0xc00456c7U' 'T23_GET_DEFAULT_BIN_PATH 0xc00456c8U'; do
		grep -q "^#define $df\$" "$1" || { echo "number of ${df% *}"; return 1; }
	done
	body "$1" 'static long regtrace_isp_m0_ioctl_body(' | tr -s ' \n' ' ' > "$W/b"
	has 'ret = -ENOIOCTLCMD;' "unknown isp-m0 command answered with 0" || return 1
	body "$1" 'static long regtrace_framechan_ioctl_body(' | tr -s ' \n' ' ' > "$W/b"
	F=$(sed -n 's/.*\(if (format\.type != 1.*format\.pix\.colorspace != [0-9]*) {\) ret = -EINVAL; break; } if (ACCESS_ONCE(t23_bp_graph)) ret = t23_bypass_set_fmt.*/\1/p' "$W/b")
	[ -n "$F" ] || { echo "SET_FMT takes any format"; return 1; }
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
#define __user
#define KERN_ERR ""
#define printk(...) ((void)0)
#define BIT(n) (1UL << (n))
typedef uint32_t u32;
static int regtrace_t23_sensor_registered, t23_sensor_input = -1, t23_fs_kmode, fault;
static unsigned long copy_to_user(void *d, const void *s, size_t n) { if (fault) return n; memcpy(d, s, n); return 0; }
static unsigned long copy_from_user(void *d, const void *s, size_t n) { if (fault) return n; memcpy(d, s, n); return 0; }
static int tx_isp_sinfo_get_driver(unsigned int i, char *n, unsigned int sz, unsigned short *a)
{
	static const char *const d[] = { "sc1a4t", "gc1084" };
	(void)a; if (i > 1) return -ENOENT; snprintf(n, sz, "%s", d[i]); return 0;
}
EOF
	body "$1" 'static long regtrace_tx_isp_get_sensor_input('; body "$1" 'static long t23_sensor_record_ioctl('
	body "$1" 'static long t23_sensor_input_ioctl('; body "$1" 'static long t23_bin_path_ioctl('
	echo 'struct fmt { uint32_t type; struct { uint32_t field, colorspace; } pix; };'
	echo "static int bad(struct fmt format) { $F return 1; } return 0; }"
	cat <<'EOF'
#define CK(c, m) do { if (!(c)) { printf("%s\n", m); return 1; } } while (0)
#define A(x) ((unsigned long)(x))
static int gin(void) { int v = 77; regtrace_tx_isp_get_sensor_input(A(&v)); return v; }
static int sin_(int v) { return t23_sensor_input_ioctl(A(&v)); }
int main(void)
{
	char rec[84], p[64], q[64]; uint32_t t, f, c;
	memset(rec, 0x41, sizeof(rec)); CK(t23_sensor_record_ioctl(true, A(rec)) == -EINVAL && gin() == -1, "unterminated name");
	strcpy(rec, "bogus"); CK(t23_sensor_record_ioctl(true, A(rec)) == -EINVAL && gin() == -1 && !regtrace_t23_sensor_registered, "bogus name");
	CK(sin_(0) == -EINVAL, "S_INPUT without a sensor"); CK(sin_(-1) == 0, "S_INPUT none");
	strcpy(rec, "gc1084"); CK(t23_sensor_record_ioctl(false, A(rec)) == -EINVAL, "DEL before REGISTER");
	CK(t23_sensor_record_ioctl(true, A(rec)) == 0 && gin() == -1, "REGISTER"); CK(t23_sensor_record_ioctl(true, A(rec)) == 0, "REGISTER again after a killed streamer");
	CK(sin_(2) == -EINVAL && sin_(-2) == -EINVAL && gin() == -1, "S_INPUT range"); CK(sin_(1) == 0 && gin() == 1, "S_INPUT 1"); CK(sin_(0) == 0 && gin() == 0, "S_INPUT 0");
	CK(t23_sensor_record_ioctl(false, A(rec)) == -EINVAL && gin() == 0, "DEL of the selected sensor"); CK(sin_(-1) == 0 && gin() == -1, "S_INPUT back to none");
	strcpy(rec, "bogus"); CK(t23_sensor_record_ioctl(false, A(rec)) == -EINVAL && regtrace_t23_sensor_registered, "DEL of another name");
	strcpy(rec, "gc1084"); CK(t23_sensor_record_ioctl(false, A(rec)) == 0 && gin() == -1 && sin_(0) == -EINVAL, "DEL");
	fault = 1; CK(t23_sensor_record_ioctl(true, A(rec)) == -EFAULT && t23_sensor_input_ioctl(A(rec)) == -EFAULT && t23_bin_path_ioctl(true, A(rec)) == -EFAULT && t23_bin_path_ioctl(false, A(rec)) == -EFAULT, "bad pointer"); fault = 0;
	t23_fs_kmode = 1; memset(rec, 0, sizeof(rec)); CK(t23_sensor_record_ioctl(true, A(rec)) == 0 && gin() == 0, "fast start registers without a name"); t23_fs_kmode = 0;
	memset(q, 0xaa, 64); CK(t23_bin_path_ioctl(false, A(q)) == 0 && q[0] == 0 && q[63] == 0, "bin path before SET");
	memset(p, 'x', 64); CK(t23_bin_path_ioctl(true, A(p)) == 0 && t23_bin_path_ioctl(false, A(q)) == 0 && strlen(q) == 63, "bin path kept, terminated");
	for (t = 0; t < 4; t++) for (f = 0; f < 70; f++) for (c = 0; c < 12; c++)
		CK(bad((struct fmt){ t, { f, c } }) == !(t == 1 && (f == 0 || f == 1 || f == 4) && c == 8), "SET_FMT check");
	return 0;
}
EOF
	} > "$W/m.c"
	"$CC" -w -O1 -o "$W/m" "$W/m.c" 2> "$W/cc.log" || { head -3 "$W/cc.log"; return 3; }
	timeout 20 "$W/m"
}
if [ $mut -eq 0 ]; then run "$C" || { echo "$N: FAIL"; exit 1; }; echo "$N: OK"; exit 0; fi
run "$C" > /dev/null || { echo "$N: base already fails"; exit 1; }
k=0; t=0
while IFS='|' read -r l m; do
	t=$((t + 1)); sed "$m" "$C" > "$W/c.c"; cmp -s "$C" "$W/c.c" && { echo "$N: mutation $l does not apply"; exit 1; }
	run "$W/c.c" > /dev/null; [ $? = 1 ] && k=$((k + 1)) || echo "$N: mutation $l survived"
done <<'MUT'
m0_ok|/^static long regtrace_isp_m0_ioctl_body/,/^}/s/ret = -ENOIOCTLCMD;/ret = 0;/
reg_any|/^static long t23_sensor_record_ioctl/,/^}/s/if (!strcmp(name, drv))/if (1)/
reg_noterm|/^static long t23_sensor_record_ioctl/,/^}/s/name\[sizeof(name) - 1\] = .*;/return 0;/
del_any|/^static long t23_sensor_record_ioctl/,/^}/s/if (!add \&\& (.*$/if (0)/
del_selected|/^static long t23_sensor_record_ioctl/,/^}/s/ .. t23_sensor_input != -1))/))/
keep_input|/^static long t23_sensor_record_ioctl/,/^}/s/^    t23_sensor_input = .*$//
kmode_none|/^static long t23_sensor_record_ioctl/,/^}/s/t23_fs_kmode ? 0 : -1/t23_fs_kmode ? -1 : -1/
input_unreg|/^static long t23_sensor_input_ioctl/,/^}/s/!regtrace_t23_sensor_registered/0/
input_lost|/^static long t23_sensor_input_ioctl/,/^}/s/^    t23_sensor_input = input;$//
ginput_zero|/^static long regtrace_tx_isp_get_sensor_input/,/^}/s/(u32)t23_sensor_input/0U/
path_lost|/^static long t23_bin_path_ioctl/,/^}/s/^    memcpy(path.*$//
path_noterm|/^static long t23_bin_path_ioctl/,/^}/s/^    buf\[sizeof.*$//
path_number|s/^#define T23_GET_DEFAULT_BIN_PATH .*$/#define T23_GET_DEFAULT_BIN_PATH 0xc00456c9U/
input_unrouted|/^static long regtrace_tx_isp_ioctl_body/,/^}/s/return t23_sensor_input_ioctl(arg);/return 0;/
fmt_type|s/if (format.type != 1 .. format/if (format.type != 1 \&\& format/
fmt_field|s/format.pix.field)) & 0x13U)/format.pix.field)) \& 0x17U)/;s/(BIT(format.pix.field) & 0x13U)/(BIT(format.pix.field) \& 0x17U)/
fmt_range|s/format.pix.field > 4 .. //
fmt_color|s/^            format.pix.colorspace != 8) {/            format.pix.colorspace != 3) {/
MUT
[ $k = $t ] || { echo "$N --mutate: FAILED ($k of $t)"; exit 1; }
echo "$N --mutate: $k/$t source mutations killed"
