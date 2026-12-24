#!/bin/sh
# check_t23_ivdc_ring_free_2093.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2093)
# IVDC direct mode: regtrace_t23_ivdc_free_ring freed the channel 0 line ring but kept regtrace_t23_ivdc_ring_n and
# regtrace_t23_ivdc_ring_paddr, and IVDC reg 0x34 still holds the freed address, so the #800 guard
# regtrace_t23_ivdc_ring_check answered "ring in place" and the next channel 0 STREAMON let the IVDC DMA write into
# freed pages (REQBUFS(0), or a REQBUFS whose allocation failed after the old ring was freed).  Stock has no ring
# guard (ivdc_pad_event_handle 0x1cdac case 0x3000008 frees the ring too); the guard is ours (#800, beyond vendor).
# Host model: the real bodies of both functions against stubs (register bank, dma_free_coherent recorder).
# --mutate: every source mutant must make the model fail.
N=check_t23_ivdc_ring_free_2093
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}; F=$D/tx_isp_t23_core.c
[ -r "$F" ] || { echo "$N: $F not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT

model() {	# model <core.c>
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#define __iomem
#define KERN_ERR ""
#define EIO 5
#define printk(...) ((void)0)
typedef uint32_t dma_addr_t;
struct t23_ivdc_reg { uint32_t off, val; };
static uint32_t bank[0x40];
static void *regtrace_t23_ivdc_base(void) { return bank; }
#define readl(a) (*(volatile uint32_t *)(a))
static int t23_ivdc_direct_mode = 1;
static void *t23_ivdc_dev;
static void *regtrace_t23_ivdc_ring_virt; static size_t regtrace_t23_ivdc_ring_size; static dma_addr_t regtrace_t23_ivdc_ring_dma;
static int regtrace_t23_ivdc_ring_n; static uint32_t regtrace_t23_ivdc_ring_paddr;
static struct t23_ivdc_reg regtrace_t23_ivdc_ring_regs[8];
static unsigned int regtrace_t23_ivdc_bits_lost;
static int freed, quiesced, rewritten;
static void regtrace_t23_ivdc_ring_quiesce(void) { quiesced++; }
static void dma_free_coherent(void *d, size_t s, void *v, dma_addr_t a) { (void)d; (void)s; (void)v; (void)a; freed++; }
static void regtrace_t23_ivdc_write_regs(const struct t23_ivdc_reg *r, int n) { (void)r; (void)n; rewritten++; bank[0x34 / 4] = 0x0badf00d; }
EOF
	for re in '^static void regtrace_t23_ivdc_free_ring[(]void[)]$' '^static int regtrace_t23_ivdc_ring_check[(]const char [*]why[)]$'; do
		b=$(awk -v re="$re" '$0 ~ re {p=1} p {print} p && /^}/ {exit}' "$1")
		[ -n "$b" ] || { echo "function not found: $re" >&2; return 3; }
		printf '%s\n' "$b"
	done
	cat <<'EOF'
static int bad;
static void eq(const char *w, long got, long want) { if (got != want) { if (!bad) printf("%s = %ld, want %ld\n", w, got, want); bad = 1; } }
int main(void)
{
	static char ring[64];
	/* programmed ring: the guard lets STREAMON through */
	regtrace_t23_ivdc_ring_virt = ring; regtrace_t23_ivdc_ring_size = 64; regtrace_t23_ivdc_ring_dma = 0x2000000;
	regtrace_t23_ivdc_ring_n = 8; regtrace_t23_ivdc_ring_paddr = 0x2000000; bank[0x34 / 4] = 0x2000000;
	eq("programmed ring accepted", regtrace_t23_ivdc_ring_check("t"), 0);
	/* REQBUFS(0): ring freed, 0x34 still holds the freed address */
	regtrace_t23_ivdc_free_ring();
	eq("ring freed", freed, 1); eq("ring quiesced", quiesced, 1);
	eq("ring_n after free", regtrace_t23_ivdc_ring_n, 0); eq("ring_paddr after free", regtrace_t23_ivdc_ring_paddr, 0);
	eq("STREAMON onto the freed ring refused", regtrace_t23_ivdc_ring_check("t"), -EIO);
	eq("freed ring not rewritten", rewritten, 0);
	/* a second free (alloc failed after the free) stays harmless */
	regtrace_t23_ivdc_free_ring(); eq("double free", freed, 1);
	return bad;
}
EOF
	} > "$W/m.c"
	"$CC" -O1 -w -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}

out=$(model "$F"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (freed IVDC ring drops ring_n / ring_paddr: the #800 guard refuses the next channel 0 STREAMON)"
[ $mut = 1 ] || exit 0
k=0; n=0
S='/^static void regtrace_t23_ivdc_free_ring(void)$/,/^}/'
while IFS='|' read -r lbl m; do
	[ -n "$lbl" ] || continue
	n=$((n + 1)); sed "$S$m" "$F" > "$W/mut.c"
	cmp -s "$W/mut.c" "$F" && { echo "$N: mutation $lbl does not apply"; exit 1; }
	o=$(model "$W/mut.c"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $lbl killed ($(printf '%s\n' "$o" | head -1))"
	else echo "$N: mutation $lbl survived (rc $r)"; fi
done <<'MUT'
keep_n|{/regtrace_t23_ivdc_ring_n = 0;/d}
keep_paddr|{/regtrace_t23_ivdc_ring_paddr = 0;/d}
MUT
[ $k = $n ] && [ $n -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
