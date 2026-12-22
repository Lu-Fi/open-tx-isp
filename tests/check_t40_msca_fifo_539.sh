#!/bin/sh
# check_t40_msca_fifo_539.sh [--mutate]   (openimp #539)
# T40 Tzn_Msca_addr_fifo_write / Tzn_Msca_addr_fifo_read / tisp_g_draw_attr work on typed scaler state
# (struct t40_msca_chan, struct t40_msca_draw_unit, struct t40_draw_unit_user) and stay stock-equal.  Source guard on
# driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_msca_fifo_539.py when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the source
# guard (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_msca_fifo_539: $f not readable"; exit 1; }
src() {
	body=$(awk '/^struct t40_msca_draw_unit \{$/{p=1} /^struct t40_msca_chan \{$/{p=1} /^struct t40_draw_unit_user \{$/{p=1}
		/^static struct t40_msca_chan \*t40_msca_chans\(uint32_t group\)$/{p=1} /^static uint32_t t40_msca_fifo_adjust\(const struct t40_msca_chan \*chan\)$/{p=1}
		/^int64_t Tzn_Msca_addr_fifo_write\(uint32_t group, uint32_t channel, uint32_t y_phys, uint32_t uv_phys\)$/{p=1}
		/^uint32_t Tzn_Msca_addr_fifo_read\(uint32_t group, uint32_t channel, uintptr_t y_out, uintptr_t uv_out\)$/{p=1}
		/^int64_t tisp_g_draw_attr\(uint32_t group, uintptr_t user_addr\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_msca_fifo_539: functions not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_msca_fifo_539: $what"; r=1; }
	done <<'LIST'
1@draw unit: geometry is not at +6@    uint16_t geom[4];                           /* +0x06 */
1@draw unit: colour is not at +0x10@    uint32_t color;                             /* +0x10 */
1@channel state: adjust words moved@    uint8_t reserved_000[0x14];
1@channel state: draw units are not at +0x5c@    uint8_t reserved_01a[0x5c - 0x1a];
1@channel state: adjust switch is not at +0x260@    uint8_t reserved_1dc[0x260 - 0x1dc];
1@channel state is not 616 bytes@    uint8_t reserved_264[4];
1@user unit: colour bytes are not at +0x15@    uint8_t reserved_12[3];
1@state head is not 8 bytes@    return (struct t40_msca_chan *)((unsigned char *)(group ? mscaler_s1 : mscaler_s0) + 8);
1@adjust is not gated by the switch@    if (!chan->adj_on)
1@adjust formula changed@    return ((uint32_t)chan->adj_add + (uint32_t)chan->adj_add2 - (uint32_t)chan->adj_sub) >> 1;
1@write does not add the adjust@    y = y_phys + adjust;
1@write does not add the adjust@    uv = uv_phys + adjust;
1@write: Y register@	ret = regtrace_core_write(REGTRACE_T40_MSCA_Y_FIFO_WRITE_REG + bank, y);
1@write: UV register@		ret = regtrace_core_write(REGTRACE_T40_MSCA_UV_FIFO_WRITE_REG + bank, uv);
1@read: Y register@    ret = regtrace_core_read(REGTRACE_T40_MSCA_Y_FIFO_READ_REG + bank, &y);
1@read: low bits are not cleared@    y &= ~7U;
1@read: low bits are not cleared@    uv &= ~7U;
1@read does not remove the adjust@    y -= adjust;
1@read does not remove the adjust@    uv -= adjust;
1@draw attr: unknown types must only report the type@            if (s->type > 2)
1@draw attr: colour byte order@            d->color[0] = (uint8_t)(s->color >> 16);
1@draw attr: extra word is for type 1 only@            if (s->type == 1)
0@raw state offsets are back@(state + 608)
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_msca_fifo_539: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_msca_fifo_539: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_msca_fifo_539: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^    uint8_t reserved_1dc\[0x260 - 0x1dc\];$/    uint8_t reserved_1dc[0x25c - 0x1dc];/
s/^    if (!chan->adj_on)$/    if (chan->adj_on)/
s/^    y = y_phys + adjust;$/    y = y_phys;/
s/^    uv &= ~7U;$/    uv \&= ~3U;/
s/^            if (s->type > 2)$/            if (s->type > 3)/
s/mscaler_s1 : mscaler_s0) + 8);$/mscaler_s1 : mscaler_s0));/
MUT
	echo "check_t40_msca_fifo_539: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_msca_fifo_539: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_msca_fifo_539.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" 2>&1)
echo "$out" | grep -q '^RESULT: PASS$' || { echo "$out" | tail -6; echo "check_t40_msca_fifo_539: oracle FAIL"; exit 1; }
echo "check_t40_msca_fifo_539: oracle ok (stock == ours)"
