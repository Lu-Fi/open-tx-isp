#!/bin/sh
# t30_direct_uv_2626_host.sh [--mutate] [driver.c]   (Lu-Fi/openimp #2626)
# A core output channel linked without the LFB bit (direct writer, NV12/NV21) has two writers: Y at 0xb24 and UV at
# 0xba4.  The vendor ISR (tx-isp-t30.ko 0xd8f0, 0xde60) switches both through isp_enable_dma_transfer (0xc274: UV
# first, 2 = on, 3 = cancel).  Ours switched Y only, so UV kept the "on" of the last LFB session with the old bank
# addresses, and was never cancelled when no buffer was queued.  Real function texts against a register model.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
f=${1:-$(dirname "$0")/../driver/t30/tx_isp_t30_recovered.c}
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t30_direct_uv_2626_host: SKIP (no cc)"; exit 0; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fn() { # body of the static function $1 (not its prototype)
	awk -v n="$1" 'index($0, " " n "(") && /^static/ {p=1; b=""} p{b=b $0 "\n"} p&&/;$/&&b !~ /{/{p=0} p&&/^}/{printf "%s", b; exit}' "$f"
}
xf=$(fn tx_isp_t30_core_dma_transfer); en=$(fn tx_isp_t30_core_direct_enable); on=$(fn tx_isp_t30_ispcore_stream_on)
[ -n "$xf" ] && [ -n "$en" ] && [ -n "$on" ] || { echo "t30_direct_uv_2626_host: FAIL (function not found)"; exit 1; }
# the writer part of the stream-on: from the format switch to its end
sw=$(printf '%s\n' "$on" | awk '/^\tswitch \(chan->fmt.pix.pixelformat\)/{p=1} p{print} p&&/^\t}/{exit}')
[ -n "$sw" ] || { echo "t30_direct_uv_2626_host: FAIL (stream-on switch not found)"; exit 1; }
run() { # $1 = sed expression (mutation)
	{
		cat <<'M'
#include <stdio.h>
#include <string.h>
typedef unsigned int u32; typedef unsigned char u8;
#define BIT(n) (1u << (n))
#define EINVAL 22
enum { V4L2_PIX_FMT_NV12 = 0x3231564e, V4L2_PIX_FMT_NV21 = 0x3132564e, V4L2_PIX_FMT_SBGGR12 = 1, V4L2_PIX_FMT_SGBRG12, V4L2_PIX_FMT_SGRBG12, V4L2_PIX_FMT_SRGGB12 };
struct pad { struct { u32 flag; } link; };
struct tx_isp_t30_core_output_channel { struct { struct { u32 pixelformat; } pix; } fmt; int index; struct pad *pad; u8 bank_flag[5]; u8 dma_state, usingbanks; };
static u32 reg[0x400]; static u32 wr[64]; static int nw;
static u32 APICAL_READ_32(u32 a) { return reg[a / 4]; }
static void APICAL_WRITE_32(u32 a, u32 v) { reg[a / 4] = v; if (nw < 64) wr[nw++] = a; }
M
		printf '%s\n%s\n' "$xf" "$en" | sed "$1"
		echo 'static int streamon(struct tx_isp_t30_core_output_channel *chan) { struct pad *pad = chan->pad; u32 base = 0xb00 + chan->index * 0x100, primary;'
		printf '%s\n' "$sw" | sed "$1"
		cat <<'M'
	return 0; }
#define CK(c, m) do { if (!(c)) { printf("%s fmt=%x ch=%d (line %d)\n", m, fmt, ch, __LINE__); bad++; } } while (0)
int main(void)
{
	static const u32 fmts[] = { V4L2_PIX_FMT_NV12, V4L2_PIX_FMT_NV21, V4L2_PIX_FMT_SRGGB12 };
	int bad = 0, i, ch;

	for (i = 0; i < 3; i++) for (ch = 0; ch < 2; ch++) {
		u32 fmt = fmts[i], b = 0xb00 + ch * 0x100, uv0;
		int two = i < 2;
		struct pad pad = { { 0x10 } };
		struct tx_isp_t30_core_output_channel c;

		memset(&c, 0, sizeof(c)); c.fmt.pix.pixelformat = fmt; c.index = ch; c.pad = &pad; c.usingbanks = 2;
		memset(reg, 0, sizeof(reg));
		reg[(b + 0x24) / 4] = reg[(b + 0xa4) / 4] = 2;	/* left on by an LFB session */
		uv0 = 2;
		CK(streamon(&c) == 0, "stream-on failed");
		CK(reg[(b + 0x24) / 4] == 3, "Y writer not cancelled at stream-on");
		CK(reg[(b + 0xa4) / 4] == (two ? 3 : uv0), two ? "UV writer still on at stream-on (old bank addresses)" : "raw: UV writer touched");
		/* no buffer: nothing changes */
		nw = 0; tx_isp_t30_core_direct_enable(&c);
		CK(nw == 0 && !c.dma_state, "write without a change");
		/* next bank (1) filled: both writers on, UV first */
		c.bank_flag[1] = 1; nw = 0; tx_isp_t30_core_direct_enable(&c);
		CK(c.dma_state == 1 && reg[(b + 0x24) / 4] == 2, "Y writer not on");
		CK(!two || reg[(b + 0xa4) / 4] == 2, "UV writer not on");
		CK(nw == (two ? 2 : 1) && wr[0] == b + (two ? 0xa4 : 0x24) && wr[nw - 1] == b + 0x24, "writer order");
		/* the bank ran empty: both off */
		c.bank_flag[1] = 0; nw = 0; tx_isp_t30_core_direct_enable(&c);
		CK(c.dma_state == 0 && reg[(b + 0x24) / 4] == 3, "Y writer not cancelled without a buffer");
		CK(!two || reg[(b + 0xa4) / 4] == 3, "UV writer not cancelled without a buffer");
		CK(two || nw == 1, "raw: more than one write");
		/* the LFB link keeps its writers */
		pad.link.flag = 0x20; reg[(b + 0x24) / 4] = reg[(b + 0xa4) / 4] = 2;
		streamon(&c);
		CK(reg[(b + 0x24) / 4] == 2 && reg[(b + 0xa4) / 4] == 2, "LFB link: writer cancelled");
	}
	return bad ? 1 : 0;
}
M
	} > "$t/h.c"
	"$CC" -w -O1 -o "$t/h" "$t/h.c" 2> "$t/cc" || { head -5 "$t/cc"; return 2; }
	timeout 20 "$t/h" > "$t/out"
}
run ''; rc=$?
[ $rc -eq 0 ] || { echo "t30_direct_uv_2626_host: FAIL"; head -8 "$t/out" 2>/dev/null; exit 1; }
[ $mut -eq 1 ] || { echo "t30_direct_uv_2626_host: PASS"; exit 0; }
n=0; k=0
cat > "$t/mut" <<'M'
s/tx_isp_t30_core_dma_transfer(chan, chan->dma_state);/APICAL_WRITE_32(base + 0x24, chan->dma_state ? 0x02 : 0x03);/
s/tx_isp_t30_core_dma_transfer(chan, 0);/APICAL_WRITE_32(base + 0x24, 0x03);/
s/tx_isp_t30_core_dma_transfer(chan, 0);/tx_isp_t30_core_dma_transfer(chan, 1);/
s/tx_isp_t30_core_dma_transfer(chan, chan->dma_state);/tx_isp_t30_core_dma_transfer(chan, 1);/
s/on ? 0x02 : 0x03/on ? 0x03 : 0x02/
s/if (!(pad->link.flag & BIT(5)))/if (1)/
s/V4L2_PIX_FMT_NV21)/V4L2_PIX_FMT_NV12)/
s/base + 0xa4/base + 0xa0/
M
while IFS= read -r m; do
	n=$((n + 1)); run "$m"; rc=$?
	[ $rc -eq 1 ] && k=$((k + 1)) || echo "mutant not killed (rc $rc): $m"
done < "$t/mut"
[ $k -eq $n ] || { echo "t30_direct_uv_2626_host: FAIL ($k/$n mutants)"; exit 1; }
echo "t30_direct_uv_2626_host: PASS ($k/$n mutants fail)"
