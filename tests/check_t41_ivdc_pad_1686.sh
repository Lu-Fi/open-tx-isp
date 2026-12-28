#!/bin/sh
# check_t41_ivdc_pad_1686.sh [--mutate]   (openimp #1686, #1691, #539)
# T41 ivdc_pad_event_handle and ivdc_core_ops_init are readable C rebuilt from the stock tx-isp-t41.ko (0xf25c,
# 0xed98).  The lifted pad handler tested the link flag word +0x14 instead of the pad type byte +5 (#1691) and
# returned a pad word instead of the remote error for GET_FORMAT / STREAM_ON / STREAM_OFF (#1686).
# Source guard on driver/t41/tx_isp_t41_recovered.c (stock facts), --mutate: every source mutant must fail.
# Behaviour proof: tools/ko_emu/oracle_t41_ivdc_pad_event.py and oracle_t41_ivdc_init.py (Unicorn, stock
# instructions vs our object) when T41_OEM_KO and T41_RECOVERED_O are set.
# No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
[ -r "$f" ] || { echo "check_t41_ivdc_pad_1686: $f not readable"; exit 1; }
# src: source text on stdin -> 0 when every stock fact is present
src() {
	body=$(awk '/^struct t41_ivdc_pad_view \{/{p=1} /^static int t41_ivdc_remote_ret\(int ret\)$/{p=1} /^int ivdc_pad_event_handle\(int32_t \*pad_word, int event, void \*data\)$/{p=1} /^int64_t ivdc_core_ops_init\(uintptr_t sd, uintptr_t arg\)$/{p=1} p{print} p&&/^}/{p=0}')
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t41_ivdc_pad_1686: $what"; r=1; }
	done <<'LIST'
1@pad handler not found@int ivdc_pad_event_handle(int32_t *pad_word, int event, void *data)
1@pad type byte is not at +5 (#1691, stock lbu v0,5(a0))@	uint8_t type;				/* +0x05 pad type, 0 = undefined */
1@entry test does not read the pad type (#1691)@if (pad->type == 0 || (unsigned int)(event - TX_ISP_FRAME_EVENT_GET_FORMAT) >= 8)
1@-ENOIOCTLCMD of the remote is not mapped to 0 (stock 0xf2f8..0xf308)@return ret == -ENOIOCTLCMD ? 0 : ret;
3@GET_FORMAT / STREAM_ON / STREAM_OFF do not return the remote result (#1686)@return t41_ivdc_remote_ret(tx_isp_send_event_to_remote(sd->remote, event,
2@GET_FORMAT / SET_FORMAT with an invalid pad do not return -1@            return -1;
1@BUFFER_DONE does not go to the +0x104 remote@return tx_isp_send_event_to_remote(sd->remote_done, event, data);
1@STREAM_ON does not write IVDC 0x04 = 2@regs[0x04 / 4] = 2;
1@STREAM_ON does not write IVDC 0x08 = 0xc@regs[0x08 / 4] = 0xc;
1@SET_FORMAT threshold default is not height / 2@ivdc_threshold_line = half_height;
1@SET_FORMAT does not keep a set 0x24 mode field@if ((regs[0x24 / 4] & 0x700) == 0)
1@REQBUFS: a failed allocation does not return -ENOMEM@return -ENOMEM;
1@REQBUFS: width above 3072 does not force direct mode 2@if (width > 3072)
1@release does not keep the buffer on a remote error@if ((ret != 0 && ret != -ENOIOCTLCMD) || ivdc->buf_vaddr == 0)
1@init function not found@int64_t ivdc_core_ops_init(uintptr_t sd, uintptr_t arg)
1@init: memory mode does not write mode 1@->mode = 1;
1@init: direct mode does not select 5@*(volatile uint32_t *)(uintptr_t)T41_IVDC_DIRECT_WORD = 5;
1@init: direct mode does not end with mode 0x41100@->mode = 0x41100;
1@init: start does not skip state 3@if (ivdc->state == 3)
1@init: bounded reset wait is gone (#1262)@if (t41_ivdc_reset_finish((volatile uint32_t *)regs)) {
2@init: t41_ivdc_started is not set on both direct-mode exits (#1261 B, #1318 R2)@t41_ivdc_started = true;
LIST
	[ "$(printf '%s\n' "$body" | grep -c 'goto \|pad->enabled\|arg1\[5\]')" = 0 ] || { echo "check_t41_ivdc_pad_1686: lifted goto / link flag test is back"; r=1; }
	return $r
}
src < "$f" || exit 1
echo "check_t41_ivdc_pad_1686: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t41_ivdc_pad_1686: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t41_ivdc_pad_1686: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/if (pad->type == 0 || (unsigned int)(event - TX_ISP_FRAME_EVENT_GET_FORMAT) >= 8)/if (pad->index == 0 || (unsigned int)(event - TX_ISP_FRAME_EVENT_GET_FORMAT) >= 8)/
s/^	uint8_t type;				\/\* +0x05 pad type, 0 = undefined \*\/$/	uint8_t typ;/
s/return ret == -ENOIOCTLCMD ? 0 : ret;$/return ret;/
s/return t41_ivdc_remote_ret(tx_isp_send_event_to_remote(sd->remote, event, NULL));/tx_isp_send_event_to_remote(sd->remote, event, NULL); return 0;/
s/return tx_isp_send_event_to_remote(sd->remote_done, event, data);/return tx_isp_send_event_to_remote(sd->remote, event, data);/
s/regs\[0x08 \/ 4\] = 0xc;/regs[0x08 \/ 4] = 0xd;/
s/if (width > 3072)/if (width > 3071)/
s/if ((ret != 0 \&\& ret != -ENOIOCTLCMD) || ivdc->buf_vaddr == 0)/if (ret != 0 || ivdc->buf_vaddr == 0)/
s/->mode = 0x41100;/->mode = 0x41000;/
s/if (ivdc->state == 3)$/if (ivdc->state == 2)/
MUT
	echo "check_t41_ivdc_pad_1686: $k/$k source mutations killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_ivdc_pad_1686: oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
for o in oracle_t41_ivdc_pad_event oracle_t41_ivdc_init; do
	out=$(python3 "$H/../tools/ko_emu/$o.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-600}" 2>&1 | tail -1)
	case "$out" in *" 0 mismatches"*) ;; *) echo "$out"; echo "check_t41_ivdc_pad_1686: $o FAIL"; exit 1;; esac
done
echo "check_t41_ivdc_pad_1686: oracles ok (stock == ours)"
