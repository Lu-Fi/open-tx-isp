#!/bin/sh
# check_t40_mdma_irq_1657.sh [--mutate]   (openimp #1657, #539)
# T40 vic_mdma_irq_function0/1/2 are one readable body (t40_vic_mdma_irq) rebuilt from the stock tx-isp-t40.ko
# b311092b (0x3e8c / 0x43c0 / 0x495c); the lifted versions read the queue from a scaled pointer, took the bank
# address from the link argument and called the channel callback at chan+4.
# Source guard on driver/t40/tx_isp_t40_recovered.c (stock facts), --mutate: every source mutant must fail.
# Behaviour proof: tools/ko_emu/oracle_t40_mdma_irq.py (Unicorn, stock instructions vs our object: lists, counters,
# bank registers, callbacks, prints, completion; every stock instruction must run).  It runs when T40_OEM_KO and
# T40_RECOVERED_O are set (object of this tree, Kbuild flags: tests/t40_recovered_o.sh), else only the source guard.
# The same object also runs the hand state specs of the merge oracle (tools/ko_emu/hand_t40/vic_mdma_irq_function*.spec).
# With --mutate and T40_KBUILD_CMD one behaviour mutant (bank address copy dropped) is built: the oracle and each of the
# three specs must see it.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^static inline __attribute__\(\(always_inline\)\) void t40_vic_mdma_irq\(/{p=1} /^static inline void t40_mdma_(add_tail|bypass_next_bank)\(/{p=1} p{print} p&&/^}/{p=0}' "$1" > "$T/body.c"
	[ -s "$T/body.c" ] || { echo "check_t40_mdma_irq_1657: t40_vic_mdma_irq not found"; return 1; }
	r=0
	while IFS='@' read -r n what pat; do
		[ "$(grep -cF -- "$pat" "$T/body.c")" = "$n" ] || { echo "check_t40_mdma_irq_1657: $what"; r=1; }
	done <<'LIST'
1@queue is not vic +1964 + channel * 36 (stock mul 36 / +1964)@q = (struct t40_mdma_queue *)(vic + 1964 + channel * 36);
1@channel record is not the table word +812 + channel * 4@chan = *(struct t40_mdma_chan **)(vic + 812 + channel * 4);
2@channel callback is not called through chan +4 with (priv, channel, buf)@chan->frame_done(chan->priv, channel, buf);
2@finished buffer is not appended to the done list@t40_mdma_add_tail(buf, q->done);
1@bank address is not copied from the popped free buffer (stock lw a0,8(a1))@buf->addr = bank->addr;
1@re-queue is not on the busy fifo@t40_mdma_add_tail(buf, q->busy);
1@current bank address is not regs +0x380 / +0x388 by sub channel@current_addr = chan->sub == 0 ? regs[0x380 / 4] : regs[0x388 / 4];
1@bypass ring is not 5 slots@*ring_index = (*ring_index + 1) % 5;
1@bypass channel 0 mask is not 0x70000 in bits 16..19 at count 7@regs[0x300 / 4] = (regs[0x300 / 4] & 0xfff0ffff) | 0x70000;
1@completion is not vic +672@private_complete((uintptr_t)vic + 672);
1@list tail insert does not link the previous tail@prev->next = buf;
LIST
	for n in 0 1 2; do
		grep -q "t40_vic_mdma_irq(.*, $n, &text);" "$1" || { echo "check_t40_mdma_irq_1657: vic_mdma_irq_function$n does not use VIC block $n"; r=1; }
	done
	return $r
}
src "$f" || exit 1
echo "check_t40_mdma_irq_1657: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		sed "$m" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t40_mdma_irq_1657: mutation does not apply: $m"; exit 1; }
		src "$T/m.c" > /dev/null && { echo "check_t40_mdma_irq_1657: mutation survived: $m"; exit 1; }
		k=$((k + 1))
	done <<'MUT'
s/(vic + 1964 + channel \* 36);/(vic + 1964 + channel * 4);/
s/    buf->addr = bank->addr;/    (void)bank;/
s/chan->frame_done(chan->priv, channel, buf);/chan->frame_done(chan->priv, chan->sub, buf);/
s/(\*ring_index + 1) % 5;/(*ring_index + 1) % 4;/
s/ & 0xfff0ffff) | 0x70000;/ \& 0xfff0ffff) | 0x30000;/
s/private_complete((uintptr_t)vic + 672);/private_complete((uintptr_t)vic + 648);/
s/t40_vic_mdma_irq((char \*)a0, a1, a2, 2, &text);/t40_vic_mdma_irq((char *)a0, a1, a2, 1, \&text);/
s/    prev->next = buf;/    prev->prev = buf;/
MUT
	echo "check_t40_mdma_irq_1657: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_mdma_irq_1657: oracle SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
K=$H/../tools/ko_emu
spec() { python3 "$K/t33_binoracle.py" "$T40_OEM_KO" "$1" "$K/hand_t40/vic_mdma_irq_function$2.spec" --n "$3" > "$T/s.log" 2>&1; }
if [ $mut = 0 ]; then
	python3 "$K/oracle_t40_mdma_irq.py" "$T40_OEM_KO" "$T40_RECOVERED_O" --n "${N:-300}" > "$T/o.log" 2>&1 || { tail -8 "$T/o.log"; echo "check_t40_mdma_irq_1657: oracle FAIL"; exit 1; }
	[ "$(grep -c ' 0 mismatches; .*never run: -;' "$T/o.log")" = 3 ] || { tail -4 "$T/o.log"; echo "check_t40_mdma_irq_1657: oracle did not run every stock instruction"; exit 1; }
	echo "check_t40_mdma_irq_1657: oracle ok (3 functions, 0 mismatches, every stock instruction run)"
	for n in 0 1 2; do
		spec "$T40_RECOVERED_O" $n "${N:-300}" && grep -q '^t33_binoracle: [1-9][0-9]* cases, 0 mismatches' "$T/s.log" || { tail -3 "$T/s.log" | cut -c1-400; echo "check_t40_mdma_irq_1657: hand spec vic_mdma_irq_function$n FAIL"; exit 1; }
	done
	echo "check_t40_mdma_irq_1657: hand specs ok (3 functions, 0 mismatches)"
elif [ -r "${T40_KBUILD_CMD:-}" ]; then
	sed 's/    buf->addr = bank->addr;/    (void)bank;/' "$f" > "$T/om.c"
	SRC="$T/om.c" sh "$H/t40_recovered_o.sh" "$T/om.o" > "$T/omb.log" 2>&1 || { tail -5 "$T/omb.log"; echo "check_t40_mdma_irq_1657: oracle mutant does not build"; exit 1; }
	if python3 "$K/oracle_t40_mdma_irq.py" "$T40_OEM_KO" "$T/om.o" --n 80 --fn 1 > "$T/om.log" 2>&1; then echo "check_t40_mdma_irq_1657: oracle mutant survived (bank address copy)"; exit 1; fi
	grep -q 'mismatches' "$T/om.log" || { tail -3 "$T/om.log"; echo "check_t40_mdma_irq_1657: oracle mutant did not run"; exit 1; }
	echo "check_t40_mdma_irq_1657: oracle mutant killed"
	for n in 0 1 2; do
		spec "$T/om.o" $n 100 && { echo "check_t40_mdma_irq_1657: hand spec mutant survived in vic_mdma_irq_function$n"; exit 1; }
		grep -q '^t33_binoracle: [1-9][0-9]* cases, [1-9][0-9]* mismatches' "$T/s.log" || { tail -3 "$T/s.log" | cut -c1-400; echo "check_t40_mdma_irq_1657: hand spec mutant did not run"; exit 1; }
	done
	echo "check_t40_mdma_irq_1657: hand spec mutant killed (3 functions)"
else
	echo "check_t40_mdma_irq_1657: oracle mutant SKIP (T40_KBUILD_CMD)"
fi
