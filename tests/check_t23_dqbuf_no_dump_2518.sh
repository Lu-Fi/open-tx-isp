#!/bin/sh
# check_t23_dqbuf_no_dump_2518.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2518, beyond vendor)
# Host model: the real bodies of isp_printf and t23_vfc_dqbuf.  A dequeue that finds the stream off, at once or after
# its wait was ended by STREAMOFF, returns -EINVAL with one line and no dump_stack(); a bad caller still gets the dump.
N=check_t23_dqbuf_no_dump_2518
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); F=${1:-$H/../driver/t23}/tx_isp_t23_core.c
[ -r "$F" ] || { echo "$N: $F not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT

cut_blk() {	# cut_blk <source> <regex of the first line>: up to the closing line (a prototype is skipped)
	awk -v re="$2" '!p && $0 ~ re && !/;$/ {p=1; b=""} p {b=b $0 "\n"} p && !/^}/ && /^[^ \t].*;$/ {p=0} p && /^}/ {printf "%s", b; exit}' "$1"
}

model() {	# model <source> -> rc 0 when the model passes
	o=$W/m.c
	cat > "$o" <<'EOF'
#include <errno.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <sys/mman.h>
#undef __always_inline
#define __always_inline inline
#define __user
#define ERESTARTSYS 512
struct va_format { const char *fmt; va_list *va; };
static int print_level = 1, lines, dumps;
#define printk(...) (lines++, 1)
static void dump_stack(void) { dumps++; }
#define FC32(c, o)	(*(uint32_t *)((char *)(uintptr_t)(c) + (o)))
#define FC8(c, o)	(*(uint8_t *)((char *)(uintptr_t)(c) + (o)))
#define FCP(c, o)	((void *)((char *)(uintptr_t)(c) + (o)))
#define FC_BAD(p)	((p) == 0 || (uint32_t)(p) > 0xfffff000u)
#define T23_VFC_BUF_DONE_ENTRY_OFFSET	0x60U
static unsigned char ch0_pre_dequeue_vb[104];
static int isp_ch0_pre_dequeue_interrupt_process, t23_ivdc_direct_mode, waits;
static unsigned char *chan;
static long private_copy_from_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static long private_copy_to_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
#define __private_spin_lock_irqsave(l, f) ((void)(l), (void)(f))
#define private_spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
static int check_state;
static long wait_streamoff(void) { waits++; *(uint32_t *)(chan + 0x230) = 0; return 0; }
#define private_wait_event_interruptible(q, f, a) ((void)(q), (void)(f), (void)(a), wait_streamoff())
static void __fill_v4l2_buffer(void *vb, uint32_t *b) { (void)vb; (void)b; }
static void t23_vfc_queued_add_tail(uintptr_t c, uintptr_t vb) { (void)c; (void)vb; }
EOF
	for re in '^struct t23_vb2_list {' '^struct t23_vb2_buffer_view {' '^struct t23_vfc_dqbuf_channel {' \
		'^struct t23_vfc_pre_dequeue_buf {' '^int32_t isp_printf[(]' '^static __always_inline long t23_vfc_dqbuf[(]'; do
		b=$(cut_blk "$1" "$re"); [ -n "$b" ] || { echo "$N: not found: $re"; return 3; }
		printf '%s\n' "$b" >> "$o"
	done
	cat >> "$o" <<'EOF'
static int bad;
static void expect(const char *t, long rc, int l, int d, int w)
{
	if (rc != -EINVAL || lines != l || dumps != d || waits != w) {
		printf("%s: rc %ld lines %d dumps %d waits %d, want %d/%d/%d/%d\n", t, rc, lines, dumps, waits, -EINVAL, l, d, w);
		bad = 1;
	}
	lines = dumps = waits = 0;
}
int main(void)
{
	uint32_t *b;

	chan = mmap(NULL, 0x4000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	if (chan == MAP_FAILED) { printf("no low mapping\n"); return 3; }
	b = (uint32_t *)(chan + 0x2000); b[1] = 1;
	*(uint32_t *)(chan + 0x24) = 1;
	*(uint32_t *)(chan + 0x21c) = *(uint32_t *)(chan + 0x220) = (uint32_t)(uintptr_t)chan + 0x21c;
	*(uint32_t *)(chan + 0x230) = 1;
	expect("STREAMOFF ends the wait", t23_vfc_dqbuf((uintptr_t)chan, (unsigned long)b), 1, 0, 1);
	expect("stream already off", t23_vfc_dqbuf((uintptr_t)chan, (unsigned long)b), 1, 0, 0);
	b[1] = 2;
	expect("wrong buffer type", t23_vfc_dqbuf((uintptr_t)chan, (unsigned long)b), 1, 1, 0);
	return bad;
}
EOF
	"$CC" -O1 -w -o "$W/m" "$o" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}

out=$(model "$F"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (stream off: -EINVAL, one line, no stack dump)"
[ $mut = 1 ] || exit 0
k=0; n=0
while IFS='|' read -r lbl m; do
	[ -n "$lbl" ] || continue
	n=$((n + 1)); sed "$m" "$F" > "$W/mut.c"
	cmp -s "$W/mut.c" "$F" && { echo "$N: mutation $lbl does not apply"; exit 1; }
	o=$(model "$W/mut.c"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $lbl killed ($(printf '%s\n' "$o" | head -1))"
	else echo "$N: mutation $lbl survived (rc $r)"; fi
done <<'MUT'
vendor_level|s/isp_printf(1, "Streaming off/isp_printf(2, "Streaming off/
line_hidden|s/isp_printf(1, "Streaming off/isp_printf(0, "Streaming off/
dump_all|/^int32_t isp_printf(/,/^}/s/if (level >= 2)/if (level >= 1)/
dump_none|/^int32_t isp_printf(/,/^}/s/if (level >= 2)/if (level >= 9)/
MUT
[ $k = $n ] && [ $n -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
