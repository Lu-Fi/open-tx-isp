#!/bin/sh
# check_t40_vic_isr_539.sh [--mutate]   (openimp #539)
# T40 isp_vic_interrupt_service_routine is readable C (the lift was stock-equal; nothing changed in behaviour).
# Source guard (stock facts that the layout guard t40_vic_layout_check.py does not hold), --mutate: every source
# mutant must fail.  Behaviour proof: tools/ko_emu/oracle_t40_vic_isr.py (Unicorn, stock instructions vs our object:
# register writes, events, counters, VIC bytes) when T40_OEM_KO and T40_RECOVERED_NOINL_O are set (a SKIP is an error with T40_ORACLE_STRICT=1).
# No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_vic_isr_539: $f not readable"; exit 1; }
src() {
	body=$(awk '/^#define T40_VIC_ISR_ERR_BITS /{print} /^int64_t isp_vic_interrupt_service_routine\(uintptr_t a0, uint32_t a1\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_vic_isr_539: isp_vic_interrupt_service_routine not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_vic_isr_539: $what"; r=1; }
	done <<'LIST'
1@frame done is not reported for VIC 0 / 1 only, behind the owner callback word@        if (vic < 2 && sd->notify != 0)
1@frame-start work is not limited to VIC 0 / 1 (status bit 4)@    if (vic < 2 && (status & 0x10)) {
1@error bits do not reset the VIC through the device register base@        writel(5, (void __iomem *)(uintptr_t)(dev->regs + bank));
1@error mask is not bits 9..31@#define T40_VIC_ISR_ERR_BITS 0xfffffe00u
1@error bits are not tested with the mask@    if (status & T40_VIC_ISR_ERR_BITS)
1@DMA status is not masked@    dma = ~mask_dma & readl(
1@VIC 0 channel 1: stock calls the MDMA handler before the counter@            vic_mdma_irq_function0(dev, dev->selector[0], 1);
2@VIC 1 MDMA handler does not get the device and selector 1@            vic_mdma_irq_function1((uintptr_t)dev, dev->selector[1],
2@VIC 2 MDMA handler does not get the device and selector 2@            vic_mdma_irq_function2((uintptr_t)dev, dev->selector[2],
1@self pointer is not range-checked like stock@    if (dev == NULL || (uintptr_t)dev > 0xfffff000)
LIST
	printf '%s\n' "$body" | grep -A1 -F 'vic_mdma_irq_function0(dev, dev->selector[0], 1);' | grep -qF 'dev->mdma_cnt[0][1]++;' ||
		{ echo "check_t40_vic_isr_539: VIC 0 channel 1 counter is not bumped after the handler"; r=1; }
	return $r
}
src < "$f" || exit 1
echo "check_t40_vic_isr_539: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_vic_isr_539: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_vic_isr_539: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/    if (vic < 2 && (status & 0x10)) {/    if (status \& 0x10) {/
s/writel(5, (void __iomem \*)(uintptr_t)(dev->regs + bank));/writel(5, (void __iomem *)(uintptr_t)(sd->regs + bank));/
s/    dma = ~mask_dma & readl(/    dma = readl(/
s/            vic_mdma_irq_function0(dev, dev->selector\[0\], 1);/            vic_mdma_irq_function0(sd, dev->selector[0], 1);/
s/        if (vic < 2 && sd->notify != 0)/        if (sd->notify != 0)/
s/^            dev->mdma_cnt\[0\]\[1\]++;$/            dev->mdma_cnt[0][0]++;/
MUT
	echo "check_t40_vic_isr_539: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_vic_isr_539: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_vic_isr.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-600}" 2>&1 | tail -1)
case "$out" in *" 0 mismatches; vendor insns run 995/995;"*) ;; *) echo "$out"; echo "check_t40_vic_isr_539: oracle FAIL"; exit 1;; esac
echo "check_t40_vic_isr_539: oracle ok (stock == ours, every stock instruction executed)"
