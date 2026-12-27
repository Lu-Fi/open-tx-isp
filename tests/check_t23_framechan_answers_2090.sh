#!/bin/sh
# check_t23_framechan_answers_2090.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2090)
# /dev/framechanN, default path: GET_FMT and QUERYBUF fill the user's record, an unknown command is refused like stock
# (tx-isp-t23.ko 0xe904: -ENOIOCTLCMD) instead of 0 with nothing written.  Host model of both functions + source guard.
N=check_t23_framechan_answers_2090
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-$(dirname "$0")/../driver/t23}; C=$D/tx_isp_t23_core.c
[ -r "$C" ] || { echo "$N: driver/t23 not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v f="$2" 'index($0, f) == 1 && !p {b=""; q=1} q{b=b $0 "\n"} q&&/;$/{q=0} q&&/^{$/{p=1; q=0; printf "%s", b; next} p{print} p&&/^}/{exit}' "$1"; }
run() {
	body "$1" 'static long regtrace_framechan_ioctl_body(' | tr -d '\n' > "$W/b"
	grep -q 'default:        ret = -ENOIOCTLCMD;' "$W/b" || { echo "unknown command answered with 0"; return 1; }
	grep -q 'case T23_FRAMECHAN_GET_FMT:        ret = regtrace_framechan_get_fmt(channel, arg);' "$W/b" || { echo "GET_FMT not routed"; return 1; }
	grep -q 'case REGTRACE_FRAMECHAN_QUERYBUF:        ret = regtrace_framechan_querybuf(channel, arg);' "$W/b" || { echo "QUERYBUF not routed"; return 1; }
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#define __user
#define ACCESS_ONCE(x) (x)
#define REGTRACE_FRAMECHAN_COUNT 4
#define REGTRACE_FRAMECHAN_QBUF_SLOTS 8
#define REGTRACE_TISP_BUF_TYPE_VIDEO_CAPTURE 1
#define TX_ISP_FRAME_WORD_INDEX 0
#define TX_ISP_FRAME_WORD_DMA 13
#define TX_ISP_FRAME_WORD_LENGTH 14
#define TX_ISP_FRAME_WORD_COUNT 17
struct regtrace_t23_frame_image_format { uint32_t type; struct { uint32_t width, height, pixelformat, field, bytesperline, sizeimage, colorspace, priv; } pix; uint32_t rest[19]; };
static struct regtrace_t23_frame_image_format regtrace_t23_framechan_formats[REGTRACE_FRAMECHAN_COUNT];
static uint32_t regtrace_framechan_qbuf_userptr[REGTRACE_FRAMECHAN_COUNT][REGTRACE_FRAMECHAN_QBUF_SLOTS];
static unsigned long copy_to_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static unsigned long copy_from_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
EOF
	body "$1" 'static long regtrace_framechan_get_fmt('; body "$1" 'static long regtrace_framechan_querybuf('
	cat <<'EOF'
#define CK(c, m) do { if (!(c)) { printf("%s\n", m); return 1; } } while (0)
int main(void)
{
	uint32_t f[28], b[17]; int i;
	regtrace_t23_framechan_formats[1].pix.width = 640; regtrace_t23_framechan_formats[1].pix.height = 360; regtrace_t23_framechan_formats[1].pix.sizeimage = 353280;
	for (i = 0; i < 8; i++) regtrace_framechan_qbuf_userptr[1][i] = 0x2000000 + i * 0x100000;
	memset(f, 0xaa, sizeof(f)); CK(regtrace_framechan_get_fmt(1, (unsigned long)f) == 0, "GET_FMT rc");
	CK(f[0] == 1 && f[1] == 640 && f[2] == 360 && f[6] == 353280 && f[27] == 0, "GET_FMT record");
	CK(regtrace_framechan_get_fmt(-1, (unsigned long)f) == -EINVAL && regtrace_framechan_get_fmt(4, (unsigned long)f) == -EINVAL && regtrace_framechan_get_fmt(1, 0) == -EINVAL, "GET_FMT range");
	memset(b, 0, sizeof(b)); b[0] = 3; b[1] = 1; b[12] = 2; CK(regtrace_framechan_querybuf(1, (unsigned long)b) == 0, "QUERYBUF rc");
	CK(b[0] == 3 && b[1] == 1 && b[12] == 2 && b[13] == 0x2300000 && b[14] == 353280, "QUERYBUF record");
	b[0] = 8; CK(regtrace_framechan_querybuf(1, (unsigned long)b) == -EINVAL, "QUERYBUF index");
	CK(regtrace_framechan_querybuf(4, (unsigned long)b) == -EINVAL && regtrace_framechan_querybuf(1, 0) == -EINVAL, "QUERYBUF range");
	return 0;
}
EOF
	} > "$W/m.c"
	"$CC" -w -O1 -o "$W/m" "$W/m.c" 2> "$W/cc.log" || { head -3 "$W/cc.log"; return 3; }
	"$W/m"
}
if [ $mut -eq 0 ]; then run "$C" || { echo "$N: FAIL"; exit 1; }; echo "$N: OK"; exit 0; fi
run "$C" > /dev/null || { echo "$N: base already fails"; exit 1; }
k=0; t=0
while IFS='|' read -r l m; do
	t=$((t + 1)); sed "$m" "$C" > "$W/c.c"; cmp -s "$C" "$W/c.c" && { echo "$N: mutation $l does not apply"; exit 1; }
	run "$W/c.c" > /dev/null; [ $? = 1 ] && k=$((k + 1)) || echo "$N: mutation $l survived"
done <<'MUT'
unknown_ok|/^static long regtrace_framechan_ioctl_body/,/^}/s/ret = -ENOIOCTLCMD;/ret = 0;/
get_unrouted|s/ret = regtrace_framechan_get_fmt(channel, arg);/ret = 0;/
get_type|/^static long regtrace_framechan_get_fmt/,/^}/s/^    format.type = .*$//
query_index|s/if (index >= REGTRACE_FRAMECHAN_QBUF_SLOTS)/if (index > REGTRACE_FRAMECHAN_QBUF_SLOTS)/
query_length|/^static long regtrace_framechan_querybuf/,/^}/s/^    words\[TX_ISP_FRAME_WORD_LENGTH\].*$//
query_addr|/^static long regtrace_framechan_querybuf/,/^}/s/^    words\[TX_ISP_FRAME_WORD_DMA\].*$//
MUT
[ $k = $t ] || { echo "$N --mutate: FAILED ($k of $t)"; exit 1; }
echo "$N --mutate: $k/$t source mutations killed"
