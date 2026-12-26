#!/bin/sh
# check_t41_msca_fifo_2500.sh [--mutate]   (openimp #2500)
# A buffer whose address is still in the MSCA address FIFO from before a stream-off is not written to it again
# (device: FIFO level 0xf0170 bits 11:8 grew by one per restart up to 5; the MSCA then wrote buffers their owner had).
# Stock (tx-isp-t41.ko 0x63074) writes every address; never cleared there either.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
run() {
	awk '/^int32_t tisp_msca_addr_fifo_write\(uint32_t chn, uint32_t y_addr, uint32_t uv_addr\)$/{p=1} p{print} p&&/^}/{exit}' \
		"$1/tx_isp_t41_recovered.c" | awk '/0x0f016cU/{exit} {print}' | tr -d '\n' | tr -s ' \t' ' ' > "$T/fn"
	grep -qF 'if (t41_msca_fifo_put(&t41_msca_fifo[chn], y_addr, uv_addr, system_reg_read(channel_base + 0x0f0170U))) return 0;' "$T/fn" ||
		{ echo "FAIL tisp_msca_addr_fifo_write: no FIFO content check before the write"; return 1; }
	awk '/^int32_t frame_chan_event\(.*[^;]$/{p=1} p{print} p&&/^}/{exit}' "$1/tx_isp_t41_recovered.c" | awk '/buffer idx = /{exit} {print}' |
		grep -qF 'if (match && match_index && t41_fs_older_due(chan_id, pending_head, match, dma)) {' ||
		{ echo "FAIL frame_chan_event: older buffers with a frame still due are ended"; return 1; }
	${CC:-cc} -Wall -I"$1" -o "$T/h" "$H/t41_msca_fifo_2500_host.c" 2>"$T/err" || { head -5 "$T/err"; return 1; }
	timeout 20 "$T/h"
}
run "$D" || { echo "check_t41_msca_fifo_2500: FAIL"; exit 1; }
[ $mut = 1 ] || exit 0
k=0
while IFS='@' read -r f e; do
	rm -rf "$T/m"; mkdir "$T/m"; cp "$D/tx_isp_t41_recovered.c" "$D/tx_isp_t41_msca_fifo.h" "$T/m/"
	sed "$e" "$D/$f" > "$T/m/$f"
	cmp -s "$D/$f" "$T/m/$f" && { echo "check_t41_msca_fifo_2500: mutant did not apply: $e"; exit 1; }
	run "$T/m" > "$T/out" 2>&1 && { echo "check_t41_msca_fifo_2500: mutant survived: $e"; exit 1; }
	grep -q FAIL "$T/out" || { echo "check_t41_msca_fifo_2500: mutant broke the build: $e"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'M'
tx_isp_t41_recovered.c@s/if (t41_msca_fifo_put(&t41_msca_fifo\[chn\]/if (0 \&\& t41_msca_fifo_put(\&t41_msca_fifo[chn]/
tx_isp_t41_recovered.c@s/system_reg_read(channel_base + 0x0f0170U)))/0))/
tx_isp_t41_msca_fifo.h@s/^			return 1;$/			return 0;/
tx_isp_t41_msca_fifo.h@s/(((ctrl) >> 8) \& 0xfU)/(((ctrl) >> 12) \& 0xfU)/
tx_isp_t41_msca_fifo.h@s/i <= level/i < level/
tx_isp_t41_msca_fifo.h@s/i <= level/i <= level + 1U/
tx_isp_t41_msca_fifo.h@s/ \&\& y < T41_MSCA_FIFO_DMA_END//
tx_isp_t41_msca_fifo.h@s/ \&\& l->uv\[k\] == uv//
tx_isp_t41_msca_fifo.h@s/^	if (!(ctrl & T41_MSCA_FIFO_FULL)) {.*$/	{/
tx_isp_t41_msca_fifo.h@s/^		l->next++;$//
tx_isp_t41_recovered.c@s/if (match \&\& match_index \&\& t41_fs_older_due/if (0 \&\& t41_fs_older_due/
tx_isp_t41_msca_fifo.h@s/^		if (y == old \&\& y)$/		if (0)/
tx_isp_t41_msca_fifo.h@s/(y == old \&\& y)/(y == old)/
tx_isp_t41_msca_fifo.h@s/^		if (y == done)$/		if (0)/
M
echo "check_t41_msca_fifo_2500: $k/$k mutants killed"
