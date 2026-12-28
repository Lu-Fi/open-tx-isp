#!/bin/sh
# check_ko_emu_fast_1670.sh [--mutate]   (Lu-Fi/openimp #1670 ko_emu speed)
# tools/ko_emu/ko_emu.py counts instructions with one UC_HOOK_BLOCK per block and hooks only the stub page and the
# stubname addresses (no Python hook per instruction), and applies SHT_REL relocations on a bytearray.  This check
# calls random functions of the stock modules (stub stops, faults, the instruction cap, NOP stubs on module functions)
# in the fast KoEmu and in the exact one (KO_EMU_EXACT path: per-instruction hook, pyelftools relocation) and needs the
# same Result (v0, v1, writes, insns, stop), module data and relocated image (tests/ko_emu_fast_1670.py).
# --mutate: each fast-path piece broken in a copy of ko_emu.py must make the comparison fail.
# Needs python3 unicorn + pyelftools and T31_OEM_KO / T23_OEM_KO / T30_OEM_KO (any of them), else SKIP.
cd "$(dirname "$0")" || exit 2
. ./oracle_local_defaults.sh
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "check_ko_emu_fast_1670: SKIP (python3 unicorn/pyelftools)"; exit 0; }
KOS=; for k in "${T31_OEM_KO:-}" "${T23_OEM_KO:-}" "${T30_OEM_KO:-}"; do [ -r "$k" ] && KOS="$KOS $k"; done
[ -n "$KOS" ] || { echo "check_ko_emu_fast_1670: SKIP (no T31/T23/T30 vendor module)"; exit 0; }
P=../tools/ko_emu/ko_emu.py
grep -q 'UC_HOOK_BLOCK, self._on_block' $P && grep -q 'def _relocate_rel' $P || { echo "check_ko_emu_fast_1670: FAIL fast path missing"; exit 1; }
rc=0; L=$(mktemp "${TMPDIR:-/tmp}/koemu.XXXXXX")
for c in 3000 200000; do
	python3 ./ko_emu_fast_1670.py $KOS --fns 40 --cases 3 --cap $c > $L 2>&1; r=$?
	[ $r = 0 ] || rc=1
	# #2377: rc >= 128 = the python process died on a signal (unicorn SIGSEGV after a fetch fault in the exact per-insn
	# mode on the T31 merge-oracle module 86b9235f), not a verdict of the comparison: say so
	[ $r -lt 128 ] || echo "check_ko_emu_fast_1670: FAIL unicorn/harness crashed (signal $((r - 128)), not a comparison result; openimp #2377)"
	tail -4 $L
done
rm -f $L
[ $rc = 0 ] || { echo "check_ko_emu_fast_1670: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	d=$(mktemp -d "${TMPDIR:-/tmp}/koemu.XXXXXX"); n=0; k=0
	K1=$(echo $KOS | cut -d' ' -f1)
	for s in 's/self.insns += size >> 2/self.insns += (size >> 2) - 1/' \
		's/if self._fast: self._at(addr)/if self._fast: pass/' \
		's/if a not in self._hooked and not STUB/if False and not STUB/' \
		's/(((val + 0x8000) >> 16) \& 0xffff))$/(((val + 0) >> 16) \& 0xffff))/' \
		's/self.insns = self.max_insns  # the count cap/pass  # the count cap/' \
		's/elif self.stop is not None and self.stop != "max_insns": self._at(epc)/elif False: pass/'; do
		n=$((n + 1)); sed "$s" $P > $d/ko_emu.py
		cmp -s $P $d/ko_emu.py && { echo "mutant $n did not apply: $s"; rc=1; continue; }
		if KO_EMU_DIR=$d python3 ./ko_emu_fast_1670.py $K1 --fns 40 --cases 3 --cap 3000 > $d/log 2>&1; then
			echo "mutant $n survived: $s"; rc=1
		else k=$((k + 1)); fi
	done
	rm -rf $d; echo "check_ko_emu_fast_1670: mutants $k/$n killed"
fi
[ $rc = 0 ] && echo "check_ko_emu_fast_1670: PASS" || echo "check_ko_emu_fast_1670: FAIL"
exit $rc
