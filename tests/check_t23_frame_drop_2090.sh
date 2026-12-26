#!/bin/sh
# check_t23_frame_drop_2090.sh [--mutate]   (Lu-Fi/openimp#2090)
# IMP_ISP_SetFrameDrop / GetFrameDrop on T23: the ioctls 0xc00456e6 / 0xc00456e7 reach tisp_set_frame_drop /
# tisp_get_frame_drop for all three outputs (stock tx-isp-t23.ko 8237acb1 0x11fd0 / 0x12088; before: the stub, 0 and
# an unfilled record), and the setter writes the stock MSCA registers (the lift wrote 0xd480 / 0xd490).
# 1. host model of the real ioctl body and the real setter / getter;  2. binary oracle of setter and getter:
# tools/ko_emu/t33_binoracle.py with tools/ko_emu/hand_t23/tisp_frame_drop_2090.spec on THIS tree's object
# (T23_OEM_KO, T23_KBUILD_CMD, python3 with unicorn + pyelftools; without them only part 1).
N=check_t23_frame_drop_2090
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); PY=$R/tools/ko_emu/t33_binoracle.py
SPEC=$R/tools/ko_emu/hand_t23/tisp_frame_drop_2090.spec; F=$R/driver/t23/tx_isp_t23_core.c; KO=${T23_OEM_KO:-}
CC=${HOSTCC:-cc}; command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
body() { awk -v re="$1" '$0 ~ re {p=1; buf=""} p {buf=buf $0 "\n"} p && /;$/ && buf !~ /{/ {p=0} p && /^}/ {printf "%s", buf; exit}' "$2"; }
model() {
	body '^static long regtrace_tx_isp_ioctl_body[(]struct file' "$1" | grep -A1 'cmd == T23_VIDIOC_SET_FRAME_DROP || cmd == T23_VIDIOC_GET_FRAME_DROP' |
		grep -q 'return t23_frame_drop_ioctl(cmd, arg);' || { echo "the frame drop ioctls do not reach the driver"; return 1; }
	{ cat <<'EOF'
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define __user
#define isp_printf(...) ((void)0)
static int t23_ivdc_direct_mode; static bool regtrace_t23_core_clks_enabled = true; static uint32_t reg[0x10000 / 4]; static int fault, writes;
static void system_reg_write(uint32_t r, uint32_t v) { reg[r / 4] = v; writes++; } static uint32_t system_reg_read(uint32_t r) { return reg[r / 4]; }
static int copy_from_user(void *d, const void *s, unsigned n) { if (fault) return n; memcpy(d, s, n); return 0; }
static int copy_to_user(void *d, const void *s, unsigned n) { if (fault) return n; memcpy(d, s, n); return 0; }
EOF
	awk '/^struct tisp_frame_drop_user \{$/{p=1} p{print} p&&/^};/{exit}' "$1"
	grep -E '^#define (T23_FRAME_DROP_|T23_VIDIOC_[SG]ET_FRAME_DROP)' "$1"
	for re in '^int64_t tisp_set_frame_drop[(]' '^static int32_t tisp_get_frame_drop[(]' '^static long t23_frame_drop_ioctl[(]'; do
		b=$(body "$re" "$1"); [ -n "$b" ] || { echo "function not found: $re" >&2; return 3; }; printf '%s\n' "$b"
	done
	cat <<'EOF'
static int bad;
static void eq(const char *w, long g, long x) { if (g != x) { if (!bad) printf("%s = 0x%lx, want 0x%lx\n", w, g, x); bad = 1; } }
int main(void)
{
	struct tisp_frame_drop_user u[3] = { { 1, 1, { 0 }, 1 }, { 0, 9, { 0 }, 9 }, { 1, 31, { 0 }, 0x55555555 } }, r[3];
	unsigned long a = (unsigned long)u, b = (unsigned long)r; int i;
	eq("set", t23_frame_drop_ioctl(0xc00456e6U, a), 0);
	eq("ch0 length", reg[0xd120 / 4], 1); eq("ch0 mask", reg[0xd124 / 4], 1);
	eq("ch1 off: length", reg[0xd220 / 4], 0); eq("ch1 off: mask", reg[0xd224 / 4], 1);
	eq("ch2 length", reg[0xd320 / 4], 31); eq("ch2 mask", reg[0xd324 / 4], 0x55555555); eq("register writes", writes, 6);
	memset(r, 0xaa, sizeof(r)); eq("get", t23_frame_drop_ioctl(0xc00456e7U, b), 0);
	eq("get enable", r[0].enable, 1); eq("get length", r[2].lsize, 31); eq("get mask", r[2].fmark, 0x55555555);
	for (i = 0; i < 3; i++) eq("get padding", r[i].pad[0] | r[i].pad[1] | r[i].pad[2], 0);
	u[2].lsize = 32; eq("last output refused", t23_frame_drop_ioctl(0xc00456e6U, a), -1); eq("refused: mask kept", reg[0xd324 / 4], 0x55555555); u[2].lsize = 31;
	u[0].lsize = 32; eq("stock: the last result counts", t23_frame_drop_ioctl(0xc00456e6U, a), 0); u[0].lsize = 1;
	writes = 0; fault = 1; eq("set fault", t23_frame_drop_ioctl(0xc00456e6U, a), -EFAULT); eq("get fault", t23_frame_drop_ioctl(0xc00456e7U, b), -EFAULT); fault = 0;
	regtrace_t23_core_clks_enabled = false; eq("no clock", t23_frame_drop_ioctl(0xc00456e6U, a), -ENODEV); regtrace_t23_core_clks_enabled = true;
	t23_ivdc_direct_mode = 1; eq("direct mode, output 0", t23_frame_drop_ioctl(0xc00456e6U, a), -EOPNOTSUPP); eq("no register written", writes, 0);
	u[0].enable = 0; eq("direct mode, others", t23_frame_drop_ioctl(0xc00456e6U, a), 0); eq("direct mode writes", writes, 4);
	return bad;
}
EOF
	} > "$W/m.c"
	"$CC" -O1 -w -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}
oracle() {	# oracle <core.c> <n>: rc 0 equal, 1 mismatches, 2 no verdict
	( cd "$H" && sh ./t23_core_o.sh "$W/core.o" "$1" ) > "$W/b.log" 2>&1 || { tail -3 "$W/b.log"; return 2; }
	python3 "$PY" "$KO" "$W/core.o" "$SPEC" --n "$2" > "$W/o.log" 2>&1
	grep -qE 'tisp_[sg]et_frame_drop: [0-9]+ cases, [1-9][0-9]* mismatches' "$W/o.log" && return 1
	[ "$(grep -cE 'tisp_[sg]et_frame_drop: [1-9][0-9]* cases, 0 mismatches' "$W/o.log")" = 2 ] || { tail -4 "$W/o.log"; return 2; }
}
out=$(model "$F"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
orc=0
if [ -r "$KO" ] && [ -r "${T23_KBUILD_CMD:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then orc=1; fi
if [ $orc = 1 ]; then
	oracle "$F" "${N_FD:-1000}" || { cat "$W/o.log" 2>/dev/null | tail -4; echo "$N: FAILED (setter / getter differ from the vendor)"; exit 1; }
	echo "$N: ok (ioctls; vendor oracle $(grep -oE '[0-9]+ cases, 0 mismatches' "$W/o.log" | tr '\n' ' '))"
else
	[ -z "${T23_ORACLE_STRICT:-}" ] || { echo "$N: FAILED (strict: no oracle inputs)"; exit 1; }
	echo "$N: ok (ioctls; oracle SKIP: T23_OEM_KO / T23_KBUILD_CMD / python3 unicorn+pyelftools missing)"
fi
[ $mut = 1 ] || exit 0
k=0; n=0
while IFS='|' read -r l m; do
	n=$((n + 1)); sed "$m" "$F" > "$W/mut.c"
	cmp -s "$W/mut.c" "$F" && { echo "$N: mutation $l does not apply"; exit 1; }
	o=$(model "$W/mut.c"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $l killed ($(printf '%s\n' "$o" | head -1))"; else echo "$N: mutation $l survived (rc $r)"; fi
done <<'MUT'
old_registers|s/^#define T23_FRAME_DROP_REG_LSIZE  *0x120U/#define T23_FRAME_DROP_REG_LSIZE 0x480U/
mask_register|s/^#define T23_FRAME_DROP_REG_FMARK  *0x124U/#define T23_FRAME_DROP_REG_FMARK 0x128U/
stub_again|s/if (cmd == T23_VIDIOC_SET_FRAME_DROP || cmd == T23_VIDIOC_GET_FRAME_DROP)$/if (0)/
length_unbounded|/^int64_t tisp_set_frame_drop/,/^}/s/lsize >= 0x20/lsize >= 0x100/
no_clock_check|/^static long t23_frame_drop_ioctl/,/^}/s/!regtrace_t23_core_clks_enabled/0/
direct_output0|/^static long t23_frame_drop_ioctl/,/^}/s/if (direct \&\& drop\[0\].enable)/if (0)/
two_outputs|/^static long t23_frame_drop_ioctl/,/^}/s/i < 3U/i < 2U/
stack_leak|/^static long t23_frame_drop_ioctl/,/^}/s/    memset(drop, 0, sizeof(drop));/    memset(drop, 0x5a, sizeof(drop));/
MUT
[ $k = $n ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
if [ $orc = 1 ]; then
	sed 's/^#define T23_FRAME_DROP_REG_LSIZE  *0x120U/#define T23_FRAME_DROP_REG_LSIZE 0x480U/' "$F" > "$W/mut.c"
	mkdir -p "$W/t"; cp "$W/mut.c" "$W/t/tx_isp_t23_core.c"; oracle "$W/t/tx_isp_t23_core.c" 60; r=$?
	[ $r = 1 ] || { echo "$N --mutate: FAILED (the oracle does not see the old registers, rc $r)"; exit 1; }
	echo "$N: mutation old_registers killed by the oracle too"
fi
echo "$N --mutate: $k/$n source mutations killed"
