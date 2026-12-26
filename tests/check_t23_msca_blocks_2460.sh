#!/bin/sh
# check_t23_msca_blocks_2460.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2460, #2502)
# ISP masks, ISP OSD pictures and draw blocks over an ISP reset and over the end of a session.
#  - The ISP block reset of a sensor start clears the MSCA registers: every shown block is written again, on the
#    vendor frame path (frame_path=1) too (#2460, beyond vendor).
#  - A new ISP session starts without the blocks of the last one; a shown block is written once more, off (#2502).
# Host model: the real driver/t23/tx_isp_t23_osd.h + tx_isp_t23_tuning_ext.h setters against a register file, plus the
# two call sites in tx_isp_t23_core.c.
N=check_t23_msca_blocks_2460
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=$(cd "${1:-$H/../driver/t23}" && pwd)
CC=${HOSTCC:-cc}; command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v re="$1" '$0 ~ re {p=1} p {print} p && /^}/ {exit}' "$2"; }
model() {	# model <dir>
	c=$1/tx_isp_t23_core.c
	body '^static bool regtrace_t23_isp_block_reset_run[(]const char [*]reason[)]$' "$c" |
		awk '/block_resets\[0\]\+\+/{p=1} p&&/t23_osd_restart\(\);/{ok=1} END{exit !ok}' || { echo "ISP block reset does not mark the shown blocks"; return 1; }
	r=$(body '^static void t23_osd_restart[(]void[)]$' "$c")
	for f in t23_osd_mark_enabled t23_mask_mark_enabled t23_draw_mark_enabled; do
		case "$r" in *"$f(mscaler);"*) ;; *) echo "t23_osd_restart without $f"; return 1;; esac; done
	body '^static int regtrace_tx_isp_open[(]struct inode' "$c" | awk '/atomic_inc_return/{p=1} p&&/^    }$/{exit} p' |
		grep -q 't23_osd_session_open();' || { echo "a new session keeps the blocks of the last one"; return 1; }
	r=$(body '^static void t23_osd_session_open[(]void[)]$' "$c" | tr -d '\n')
	case "$r" in *"spin_lock_irqsave(&t23_osd_lock, flags);"*"t23_osd_session(mscaler);"*"t23_mask_word = 0;"*"spin_unlock_irqrestore(&t23_osd_lock, flags);"*) ;;
	*) echo "t23_osd_session_open: table or mask word not cleared under the lock"; return 1;; esac
	cat > "$W/m.c" <<EOF
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "$1/tx_isp_t23_tuning_ext.h"
#include "$1/tx_isp_t23_osd.h"
EOF
	cat >> "$W/m.c" <<'EOF'
static uint32_t reg[0x800]; static uint8_t m[2316], msca[512]; static unsigned int word; static int bad;
static int wr(void *x, unsigned int v, unsigned int r) { (void)x; reg[r / 4] = v; return 0; }
static void frame(void) { t23_osd_emit(m, wr, NULL); t23_mask_emit(m, wr, NULL, &word); t23_draw_emit(m, wr, NULL); }
static void p16(uint8_t *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static void eq(const char *w, long g, long x) { if (g != x) { if (!bad) printf("%s = 0x%lx, want 0x%lx\n", w, g, x); bad = 1; } }
static void shown(const char *w, int on)
{
	char b[80]; snprintf(b, 80, "%s: OSD enable", w); eq(b, reg[0x48 / 4], on ? 1 : 0);
	snprintf(b, 80, "%s: OSD address", w); eq(b, reg[0x768 / 4], on ? 0x4000 : 0);
	snprintf(b, 80, "%s: mask size", w); eq(b, reg[(0x404 + 64 + 16) / 4], on ? 160 << 16 | 120 : 0);
	snprintf(b, 80, "%s: mask channels", w); eq(b, reg[0x44 / 4], on ? 2 : 0);
	snprintf(b, 80, "%s: draw end", w); eq(b, reg[(0x4c4 + 16) / 4], on ? 760 << 16 | 200 : 0);
	snprintf(b, 80, "%s: draw control", w); eq(b, reg[(0x4cc + 16) / 4], on ? 3 << 8 | 1 : 0);
}
int main(void)
{
	uint8_t b[32]; int q; unsigned i;
	msca[48] = 1280 & 255; msca[49] = 1280 >> 8; msca[52] = 720 & 255; msca[53] = 720 >> 8;
	memset(b, 0, 32); b[0] = 1; b[1] = 1; b[2] = 1; p16(b + 4, 40); p16(b + 6, 40); p16(b + 8, 160); p16(b + 10, 120); b[16] = 41;
	eq("set mask", t23x_mask_block_set(m, b), 0);
	memset(b, 0, 32); b[0] = 2; t23x_osd_attr_set(m, b);
	memset(b, 0, 32); b[1] = 1; p16(b + 2, 900); p16(b + 4, 400); p16(b + 6, 128); p16(b + 8, 64); b[13] = 0x40; p16(b + 16, 512);
	eq("set osd", t23x_osd_block_set(m, msca, b, &q), 0);
	memset(b, 0, 32); b[0] = 1; b[12] = 1; p16(b + 14, 600); p16(b + 16, 100); p16(b + 18, 760); p16(b + 20, 200); b[26] = 3; b[25] = 255;
	eq("set draw", t23x_draw_block_set(m, b), 0);
	frame(); shown("set", 1);
	memset(reg, 0, sizeof(reg)); frame(); shown("after a reset, nothing marked", 0);
	t23_osd_mark_enabled(m); t23_mask_mark_enabled(m); t23_draw_mark_enabled(m); frame(); shown("after a reset", 1);
	eq("draw blocks never set stay unmarked", reg[0x4c0 / 4] | reg[(0x4c0 + 32) / 4], 0);
	t23_osd_session(m); word = 0; frame(); shown("new session, registers kept", 0);
	memset(reg, 0xff, sizeof(reg)); t23_osd_mark_enabled(m); t23_mask_mark_enabled(m); t23_draw_mark_enabled(m);
	i = t23_osd_dirty(m) | t23_mask_dirty(m) | t23_draw_dirty(m); eq("new session: nothing left to write", i, 0);
	t23x_osd_attr_get(m, b); eq("new session: OSD attribute", b[0], 0);
	return bad;
}
EOF
	"$CC" -O1 -w -I"$D" -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}
out=$(model "$D"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (shown blocks survive an ISP reset, none survives the session)"
[ $mut = 1 ] || exit 0
k=0; n=0
while IFS='|' read -r l f m; do
	n=$((n + 1)); rm -rf "$W/d"; mkdir "$W/d"
	for x in tx_isp_t23_core.c tx_isp_t23_osd.h tx_isp_t23_tuning_ext.h; do cp "$D/$x" "$W/d/"; done
	sed "$m" "$D/$f" > "$W/d/$f"
	cmp -s "$W/d/$f" "$D/$f" && { echo "$N: mutation $l does not apply"; exit 1; }
	o=$(model "$W/d"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $l killed ($(printf '%s\n' "$o" | head -1))"; else echo "$N: mutation $l survived (rc $r)"; fi
done <<'MUT'
reset_no_mark|tx_isp_t23_core.c|/^static bool regtrace_t23_isp_block_reset_run/,/^}/s/t23_osd_restart();//
restart_no_draw|tx_isp_t23_core.c|s/^    t23_draw_mark_enabled(mscaler);$//
draw_mark_wrong_byte|tx_isp_t23_osd.h|s/T23_DRAW_STRIDE \* n + 4U\])/T23_DRAW_STRIDE * n + 5U])/
session_not_called|tx_isp_t23_core.c|/^static int regtrace_tx_isp_open/,/^}/s/t23_osd_session_open();//
session_mask_word_kept|tx_isp_t23_core.c|/^static void t23_osd_session_open/,/^}/s/t23_mask_word = 0;//
session_masks_kept|tx_isp_t23_osd.h|/^static inline void t23_osd_session/,/^}/s/m\[T23_MASK_OFF + n\] = 0;/;/
session_osd_kept|tx_isp_t23_osd.h|/^static inline void t23_osd_session/,/^}/s/m\[T23_OSD_BLOCK_OFF + n\] = 0;/;/
session_draw_kept|tx_isp_t23_osd.h|/^static inline void t23_osd_session/,/^}/s/m\[T23_DRAW_OFF + n\] = 0;/;/
session_not_written_off|tx_isp_t23_osd.h|/^static inline void t23_osd_session/,/^}/s/^	t23_osd_mark_enabled(m);$//
session_mask_not_written_off|tx_isp_t23_osd.h|/^static inline void t23_osd_session/,/^}/s/^	t23_mask_mark_enabled(m);$//
session_draw_not_written_off|tx_isp_t23_osd.h|/^static inline void t23_osd_session/,/^}/s/^	t23_draw_mark_enabled(m);$//
session_attr_kept|tx_isp_t23_osd.h|/^static inline void t23_osd_session/,/^}/s/m\[T23_OSD_TYPE_OFF\] = //
MUT
[ $k = $n ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
