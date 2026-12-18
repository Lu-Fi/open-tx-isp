#!/bin/sh
# check_t41_get_fmt_1517.sh: T41 ispcore_frame_channel_get_fmt returns 0 without a memcpy on the NULL-data, NULL-channel and core+444==1 paths like the vendor (openimp #1517).
# Extracts the function, runs the 4 paths against a memcpy that records NULL sources, then mutates it (must fail).
d=${1:-$(dirname "$0")/../driver/t41}; f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [driver/t41]" >&2; exit 2; }
CC=${CC:-cc}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
awk '/^int32_t ispcore_frame_channel_get_fmt\(uintptr_t pad, uintptr_t data\)/{p=1} p{print} p&&/^}/{exit}' "$f" > "$W/fn.c"
[ -s "$W/fn.c" ] || { echo "check_t41_get_fmt_1517: function not found"; exit 1; }
cat > "$W/t.c" <<'C'
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#define LIFT_LIKELY(x) (x)
#define t41_note(...) ((void)0)
static int nullcopy, copies;
static void *fake_memcpy(void *d, const void *s, size_t n) { copies++; if (!s || !d) { nullcopy++; return d; } return memcpy(d, s, n); }
#define memcpy fake_memcpy
#include "fn.c"
#undef memcpy
static unsigned char *m32(void) { void *p = mmap(0, 4096, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS|MAP_32BIT, -1, 0); return p; }
int main(void)
{
	unsigned char *pad = m32(), *data = m32(), *chan = m32(), *core = m32(); int bad = 0, r;
	uint32_t *w;
	/* 1: data == NULL (valid channel behind pad, so only the NULL check stops the copy) */
	*(uint32_t *)(chan + 136) = (uint32_t)(uintptr_t)core; *(uint32_t *)(pad + 32) = (uint32_t)(uintptr_t)chan;
	nullcopy = copies = 0; r = ispcore_frame_channel_get_fmt((uintptr_t)pad, 0);
	if (r || copies) { puts("data NULL path wrong"); bad++; }
	/* 2: channel NULL */
	memset(pad, 0, 4096); nullcopy = copies = 0; r = ispcore_frame_channel_get_fmt((uintptr_t)pad, (uintptr_t)data);
	if (r || copies) { puts("channel NULL path wrong"); bad++; }
	/* 3: core+444 == 1 */
	memset(data, 0xaa, 256); w = (uint32_t *)chan; w[1] = 640; w[2] = 480; w[6] = 307200; *(uint32_t *)(chan + 136) = (uint32_t)(uintptr_t)core;
	*(uint32_t *)(pad + 32) = (uint32_t)(uintptr_t)chan; *(uint32_t *)(core + 444) = 1; nullcopy = copies = 0;
	r = ispcore_frame_channel_get_fmt((uintptr_t)pad, (uintptr_t)data); w = (uint32_t *)data;
	if (r || copies || w[1] != 640 || w[2] != 480 || w[6] != 307200 || data[52] || data[72] || data[0] != 0xaa) { puts("mode-1 path wrong"); bad++; }
	/* 4: core+444 != 1: memcpy 116 bytes from channel, sizeimage cleared */
	for (int i = 0; i < 116; i++) chan[i] = i + 1; *(uint32_t *)(chan + 136) = (uint32_t)(uintptr_t)core; *(uint32_t *)(core + 444) = 0; nullcopy = copies = 0;
	r = ispcore_frame_channel_get_fmt((uintptr_t)pad, (uintptr_t)data); w = (uint32_t *)data;
	if (r || copies != 1 || nullcopy || w[6] || data[0] != 1 || data[115] != 116 || data[30] != 31) { puts("copy path wrong"); bad++; }
	printf("get_fmt diffs %d\n", bad); return bad != 0;
}
C
run() { $CC -std=gnu11 -O1 -w -Wno-error=int-conversion -I"$W" -o "$W/t" "$W/t.c" && "$W/t" >/dev/null; }
run || { echo "check_t41_get_fmt_1517: FAIL real function"; exit 1; }
mut() { cp "$W/fn.c" "$W/orig.c"; sed "$2" "$W/orig.c" > "$W/fn.c"; cmp -s "$W/orig.c" "$W/fn.c" && { echo "mutation $1 did not apply"; cp "$W/orig.c" "$W/fn.c"; return 1; }
	if run 2>/dev/null; then echo "check_t41_get_fmt_1517: mutation $1 NOT detected"; cp "$W/orig.c" "$W/fn.c"; return 1; fi
	echo "check_t41_get_fmt_1517: mutation $1 detected"; cp "$W/orig.c" "$W/fn.c"; }
fail=0
mut null-data-copies 's/if (LIFT_LIKELY(data != 0))/if (1)/' || fail=1
mut null-chan-copies 's/if (channel_or_src == 0) { goto out; }/if (channel_or_src == 0) { goto do_copy; }/' || fail=1
mut mode1-copies '0,/goto out;/{s/goto out;/goto do_copy;/}' || fail=1
mut size-kept 's/\*(uint32_t \*)((char \*)dst + 24) = 0;/;/' || fail=1
[ $fail = 0 ] && echo "check_t41_get_fmt_1517: ok (4/4 mutations detected)"; exit $fail
