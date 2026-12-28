#!/bin/sh
# check_t40_core_isr_1724.sh [--mutate]   (openimp #1724, #539)
# T40 ispcore_interrupt_service_routine is readable C (was a 1460-line hybrid of lifted flow and code of our own).
# Proof of the rewrite: tools/ko_emu/oracle_t40_core_isr_self.py (Unicorn self-oracle, the object before the rewrite
# against the object after it: callee log, register writes, changed module objects, return value; 1000 cases each
# for the default and the TX_ISP_T40_BRINGUP_PARAMS build, 0 mismatches, 10 mutants die).  The old object is not kept
# in the tree, so this guard holds the facts in the source: the stock points the lift had wrong (#1724) and the
# points where ours differs from stock on purpose.  --mutate: every source mutant must fail.
# No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_core_isr_1724: $f not readable"; exit 1; }
src() {
	body=$(awk '/^struct t40_isr_chan \{$/{p=1} p{print} /^int64_t ispcore_interrupt_service_routine\(uintptr_t a0\)$/{q=1} q&&/^}/{exit}')
	[ -n "$body" ] || { echo "check_t40_core_isr_1724: ispcore_interrupt_service_routine not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_core_isr_1724: $what"; r=1; }
	done <<'LIST'
1@pre-dequeue time is not tested signed > 0 (stock 0x7b3a0 blez)@    if ((status0 & 0x2000) && isp_ch0_pre_dequeue_time > 0) {
1@shared-frame link is not divided signed (stock div)@    Tzn_Msca_addr_fifo_read((index / 3) & 255, (index % 3) & 255, (uintptr_t)y, (uintptr_t)uv);    /* stock: signed div */
1@shared-frame index is not a signed int@    int32_t index;
0@a spin-budget bail leaves the ISR before the 3A handlers, stock never does (#2121)@            return 1;
1@status word 0 is not acknowledged at +0x40024@    writel(status0, win + 0x40024);
1@status word 1 is not acknowledged at +0x40034@    writel(status1, win + 0x40034);
1@error word is not acknowledged at +0x40064@        writel(err, win + 0x40064);     /* OEM 0x7be04: error acknowledge */
1@wake word is not masked with 0x2000000@    wake &= 0x2000000;
1@second handler bank is not irq_func_cb[i + 42]@            if (irq_func_cb[i + 42] == 0) {
1@handler result 1 does not keep the earlier result@    int32_t result = 1, ret;
1@sensor 1 frame-use tick is not on the AE interrupt@            t40_isr_frame_use_tick(sd, 1);      /* stock ticks sensor 1 on the AE interrupt (OEM 0x7b364) */
1@FIFO-ready word is not 0x1617c / 0x1717c@    uint32_t ready = sensor ? 0x717c : 0x617c;
1@an address above 0xc0000000 is not replaced@        if (*y >= 0xc0000000U) {
1@channel entry is not 216 bytes@_Static_assert(sizeof(struct t40_isr_chan) == 216 && offsetof(struct t40_isr_chan, link) == 112 &&
0@frame-save path is back without a setter@saveflag
1@channel table st+628 is loaded on every IRQ, stock only in the frame legs (#1899)@    if ((status0 & 6) || (status1 & 7))
2@st+628 is loaded outside the two frame-leg conditions (#1899)@    tbl = (struct t40_isr_chan *)(uintptr_t)*(uint32_t *)(st + 628);
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_core_isr_1724: source ok"
[ $mut = 1 ] || exit 0
k=0
while read -r m; do
	[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_core_isr_1724: mutation does not apply: $m"; exit 1; }
	if sed "$m" "$f" | src > /dev/null; then echo "check_t40_core_isr_1724: mutation survived: $m"; exit 1; fi
	k=$((k + 1))
done <<'MUT'
s/    if ((status0 \& 0x2000) \&\& isp_ch0_pre_dequeue_time > 0) {/    if ((status0 \& 0x2000) \&\& isp_ch0_pre_dequeue_time != 0) {/
s/^    int32_t index;$/    uint32_t index;/
s/^        t40_isr_output0_done(a0, tbl, 0, \&y, \&uv, \&spin);$/&\n            return 1;/
s/    wake \&= 0x2000000;/    wake \&= 0x1000000;/
s/            if (irq_func_cb\[i + 42\] == 0) {/            if (irq_func_cb[i + 41] == 0) {/
s/    int32_t result = 1, ret;/    int32_t result = 0, ret;/
s/    uint32_t ready = sensor ? 0x717c : 0x617c;/    uint32_t ready = sensor ? 0x617c : 0x717c;/
s/        if (\*y >= 0xc0000000U) {/        if (*y >= 0xd0000000U) {/
s/    if ((status0 \& 6) || (status1 \& 7))/    if ((status0 \& 6) || (status1 \& 7) || 1)/
MUT
echo "check_t40_core_isr_1724: $k/$k source mutations killed"
