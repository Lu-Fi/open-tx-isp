#!/bin/sh
# check_t41_msca_done_2462.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #2462)
# T41 frame-done path of the ISP interrupt: ispcore_interrupt_service_routine / t41_isr_body (status bits 0-2) with
# t41_msca_frame_done and tisp_msca_addr_fifo_read.  The real source blocks run on the host against a register model:
# per channel a five-deep done FIFO (Y 0xf0174, UV 0xf018c, state 0xf017c bit 0 = empty) behind one sticky status bit.
# Several frames per interrupt, an empty FIFO, a full FIFO and an empty bit that never comes (bounded reads).
# A driver that reads one entry per interrupt fails (the rest stays queued and every later buffer is one frame late).
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
V=$d/tx_isp_t41_recovered.c; H=$(dirname "$0")/t41_msca_done_2462_host.c
[ -f "$V" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
cut_src() { # source -> helper + ISR done block
	awk '/^int32_t tisp_msca_addr_fifo_read\(uint32_t channel, uintptr_t y_addr_out,/ {p = 1} p {print} p && /^}/ {exit}' "$1"
	awk '/^#define T41_MSCA_DONE_STATE/ {p = 1} p {print} p && /^}/ {exit}' "$1"
	echo 'static void isr_done(char *subdev, uint32_t status0) { char *core; char *channels;'
	awk '/^static int64_t t41_isr_body\(uintptr_t a0\)$/ {b = 1}
		b && /^    if \(status0 & 0x1\) \{/ {p = 1}
		b && /Stock T41 and the working T40\/T23 ISRs fan out/ {exit}
		p {l[++n] = $0}
		END {while (n && l[n] !~ /^    }/) n--; for (i = 1; i <= n; i++) print l[i]}' "$1"
	echo '}'
}
run() { # source tag
	cut_src "$1" > "$T/t41_msca_done_cut.h"
	grep -q 'isr:frame12' "$T/t41_msca_done_cut.h" || { echo "FAIL: ISR done block not found"; return 3; }
	${HOSTCC:-gcc} -O1 -w -fno-strict-aliasing -I"$T" -o "$T/$2" "$H" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	"$T/$2"
}
run "$V" base || exit 1
if [ $mut = 1 ]; then
	n=0
	while IFS= read -r s; do
		n=$((n + 1)); sed "/^#define T41_MSCA_DONE_STATE/,/^}/{$s
}" "$V" > "$T/m.c"
		cmp -s "$V" "$T/m.c" && { echo "mutant $n did not apply: $s"; exit 1; }
		run "$T/m.c" "m$n" > "$T/out" 2>&1; rc=$?
		[ $rc = 1 ] || { echo "mutant $n: rc $rc, not killed by a case: $s"; head -3 "$T/out"; exit 1; }
	done <<-'M'
	s/T41_MSCA_DONE_MAX	8U/T41_MSCA_DONE_MAX	1U/
	s/T41_MSCA_DONE_MAX	8U/T41_MSCA_DONE_MAX	4U/
	s/T41_MSCA_DONE_MAX	8U/T41_MSCA_DONE_MAX	16U/
	s/0xf017cU/0xf0170U/
	s/channel \* 0x100U) & 1/channel * 0x80U) \& 1/
	s/channel \* 0x100U) & 1/0x100U) \& 1/
	s/!(system_reg_read(\(.*\)) & 1))/(!count || !(system_reg_read(\1) \& 1)))/
	s/isp_ch0_frm_done += count/isp_ch0_frm_done += 1/
	s/if (channel == 0)/if (1)/
	s/ - (count - 1 - i)//
	s/event_data\[2\] = y_dma\[i\]/event_data[2] = y_dma[count - 1 - i]/
	s/event_data\[3\] = uv_dma\[i\]/event_data[3] = uv_dma[0]/
	s/t41_msca_done_merged\[channel\] += count - 1/t41_msca_done_merged[channel] += count/
	s/for (i = 0; i < count; i++)/for (i = count - 1; i < count; i++)/
	M
	echo "mutants: $n/$n mutations killed"
fi
echo "check_t41_msca_done_2462: ok"
