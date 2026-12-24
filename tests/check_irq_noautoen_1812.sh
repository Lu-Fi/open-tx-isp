#!/bin/sh
# check_irq_noautoen_1812.sh <t41|t31|t23|t21> [driver dir]   (Lu-Fi/openimp#1812, T40 sibling #1800)
# tx_isp_subdev_init requests the subdev IRQ before it maps the registers (stock order on every SoC).
# The old tx_isp_request_irq enabled the line in request_threaded_irq and disabled it right after,
# so a status latched by the previous load fired at once into a handler without registers (T40:
# oops; here IRQ_NONE storms / "nobody cared").  Source guards per SoC:
#  1. tx_isp_request_irq sets IRQ_NOAUTOEN before the request and clears it after (set < request < clear);
#  2. no unconditional disable after the request (it would leave depth 2; T31: only on a live shared line);
#  3. the ISR still refuses a subdev without mapped registers.
# openimp #1900: rule 2 matches any disable spelling after the request (disable_irq / _nosync / *_irq_*disable /
# tx_isp_disable_irq), not only the old line; --mutate injects such a line after the request and must fail.
soc=${1:?usage: $0 <t41|t31|t23|t21> [driver dir|--mutate]}
if [ "${2:-}" = --mutate ]; then
	T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
	sh "$0" "$soc" >/dev/null || { echo "check_irq_noautoen_1812_$soc: unmodified tree fails, no mutant run"; exit 1; }
	cp -r "$(dirname "$0")/../driver/$soc" "$T/d"
	k=0
	for m in 'tx_isp_disable_irq(0);' 'disable_irq_nosync(1);' 'private_disable_irq(0U);'; do
		ff=$(ls "$T"/d/tx_isp_t41_recovered.c "$T"/d/tx_isp_t23_core.c "$T"/d/tx_isp_t21_recovered.c "$T"/d/tx_isp_subdev.c 2>/dev/null | head -1)
		cp "$ff" "$T/orig.c"
		awk -v m="$m" '/IRQ_NOAUTOEN\);/ && /clear/ && !x {print; print "\t" m; x=1; next} {print}' "$T/orig.c" > "$ff"
		cmp -s "$ff" "$T/orig.c" && { echo "check_irq_noautoen_1812_$soc: mutant did not apply: $m"; exit 1; }
		sh "$0" "$soc" "$T/d" >/dev/null && { echo "check_irq_noautoen_1812_$soc: mutant survived: $m"; exit 1; }
		cp "$T/orig.c" "$ff"; k=$((k + 1))
	done
	echo "check_irq_noautoen_1812_$soc: $k/$k disable mutants killed"
	exit 0
fi
d=${2:-$(dirname "$0")/../driver/$soc}
n=check_irq_noautoen_1812_$soc
case $soc in
t41) f=$d/tx_isp_t41_recovered.c
	sig='int32_t tx_isp_request_irq(uintptr_t pdev_addr, uintptr_t irq_info_addr)'
	req='private_request_threaded_irq('; dis='private_disable_irq(irq);'
	isr='if (!t41_kernel_data_ptr(regs))'; isrn=1;;
t23) f=$d/tx_isp_t23_core.c
	sig='int tx_isp_request_irq(struct platform_device *pdev, struct tx_isp_irq_info *irq_info)'
	req='private_request_threaded_irq(irq,'; dis='private_disable_irq((unsigned int)info->irq);'
	isr='if (!regtrace_t23_valid_ptr((uintptr_t)base))'; isrn=2;;
t21) f=$d/tx_isp_t21_recovered.c
	sig='int tx_isp_request_irq(struct platform_device *pdev, void *data)'
	req='private_request_threaded_irq(irq,'; dis='tx_isp_irq_line_disable((uintptr_t)data);'
	isr='!t21_isp_valid_ptr(core->registers) ||'; isrn=1;;
t31) f=$d/tx_isp_subdev.c
	sig='int tx_isp_request_irq(struct platform_device *pdev, struct tx_isp_irq_info *irq_info)'
	req='ret = request_threaded_irq(irq_num,'; dis='tx_isp_irq_info_disable(irq_info);'
	isr='if (!vic_dev || !vic_dev->vic_regs) {'; isrn=1; isrf=$d/tx_isp_core.c;;
*) echo "usage: $0 <t41|t31|t23|t21> [driver dir]" >&2; exit 2;;
esac
[ -f "$f" ] || { echo "$n: $f missing" >&2; exit 2; }
fail=0
rq=$(awk -v s="$sig" '$0 == s {p=1} p {print} p && /^}/ {exit}' "$f")
[ -n "$rq" ] || { echo "$n: tx_isp_request_irq not found"; exit 1; }
a=$(printf '%s\n' "$rq" | grep -nE 'irq_set_status_flags\((irq|irq_num), IRQ_NOAUTOEN\);' | head -1 | cut -d: -f1)
b=$(printf '%s\n' "$rq" | grep -nF "$req" | head -1 | cut -d: -f1)
c=$(printf '%s\n' "$rq" | grep -nE 'irq_clear_status_flags\((irq|irq_num), IRQ_NOAUTOEN\);' | head -1 | cut -d: -f1)
if [ -z "$a" ] || [ -z "$b" ] || [ -z "$c" ] || [ "$a" -ge "$b" ] || [ "$b" -ge "$c" ]; then
	echo "$n: tx_isp_request_irq must request the line with IRQ_NOAUTOEN set (set < request < clear)"; fail=1
fi
if [ $soc = t31 ]; then
	printf '%s\n' "$rq" | grep -B1 -F "$dis" | head -1 | grep -q 'if (line_busy)' || {
		echo "$n: the disable after the request must only run on an already live shared line"; fail=1; }
	printf '%s\n' "$rq" | grep -q 'line_busy = !idata || !irqd_irq_disabled(idata);' || {
		echo "$n: the disable must depend on the line state after the request (shared line)"; fail=1; }
	printf '%s\n' "$rq" | grep -qE 'irq_to_desc\(|irq_has_action\(' && {
		echo "$n: irq_to_desc / irq_has_action are not exported on 3.10 without SPARSE_IRQ"; fail=1; }
	[ "$(printf '%s\n' "$rq" | tail -n +"${b:-1}" | grep -cE '(^|[^a-z_])(private_)?disable_irq(_nosync)?\(|_irq_(line|info)_disable\(|tx_isp_disable_irq\(')" = 1 ] || {
		echo "$n: only the one line_busy disable may follow the request"; fail=1; }
	printf '%s\n' "$rq" | grep -q 't31_irq_gate_adopt_masked(irq_num);' || {
		echo "$n: the disable gate must record the NOAUTOEN depth"; fail=1; }
elif printf '%s\n' "$rq" | grep -qF "$dis" ||
	printf '%s\n' "$rq" | tail -n +"${b:-1}" | grep -qE '(^|[^a-z_])(private_)?disable_irq(_nosync)?\(|_irq_(line|info)_disable\(|tx_isp_disable_irq\('; then
	echo "$n: the disable after the request must be gone (IRQ_NOAUTOEN already leaves depth 1)"; fail=1
fi
[ "$(grep -cF "$isr" "${isrf:-$f}")" -ge $isrn ] || { echo "$n: the ISR must skip a subdev without mapped registers"; fail=1; }
[ $fail = 0 ] && echo "$n: ok"
exit $fail
