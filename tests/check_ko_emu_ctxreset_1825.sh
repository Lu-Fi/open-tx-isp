#!/bin/sh
# check_ko_emu_ctxreset_1825.sh [--mutate]   (Lu-Fi/openimp #1825)
# A run that faults inside a MIPS branch delay slot leaves Unicorn's "branch pending" state; the next call in the same
# instance then runs one instruction as that delay slot and continues at the old branch target (false DEVIATIONs).
# Every Unicorn call engine restores a pristine CPU context before each call: tools/ko_emu/ko_emu.py KoEmu.call,
# optdiff.py run_raw, oracle_t41_vae_direct_1480.py kcall, tests/t20_fw/vdiff/emu.py Machine.call.
# tests/ko_emu_ctxreset_1825.py: tiny self-built MIPS object, delay-slot break / unmapped / unaligned fault, then a known
# function must give its reference result in all four engines.  --mutate: dropping each restore must fail.
# No vendor input; needs python3 unicorn + pyelftools.
cd "$(dirname "$0")" || exit 2
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "check_ko_emu_ctxreset_1825: SKIP (python3 unicorn/pyelftools)"; exit 0; }
L=$(python3 ./ko_emu_ctxreset_1825.py 2>&1); rc=$?
echo "$L" | grep -v '  ok  ' | tail -6
[ $rc = 0 ] && echo "$L" | tail -1 | grep -q ': 4 engines ok, 0 bad$' || { echo "check_ko_emu_ctxreset_1825: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	d=$(mktemp -d "${TMPDIR:-/tmp}/ctx1825.XXXXXX"); n=0; k=0
	for m in 'tools/ko_emu/ko_emu.py|self.uc.context_restore(self._ctx0)       # #1825' \
		'tools/ko_emu/optdiff.py|uc.context_restore(self.e._ctx0)' \
		'tools/ko_emu/oracle_t41_vae_direct_1480.py|self.uc.context_restore(self._ctx0)' \
		'tests/t20_fw/vdiff/emu.py|uc.context_restore(self._ctx0)'; do
		f=${m%%|*}; pat=${m#*|}; n=$((n + 1))
		rm -rf "$d/t"; mkdir -p "$d/t/tools" "$d/t/tests/t20_fw"
		cp -r ../tools/ko_emu "$d/t/tools/"; cp -r t20_fw/vdiff "$d/t/tests/t20_fw/"; cp ko_emu_ctxreset_1825.py "$d/t/tests/"
		grep -qF "$pat" "$d/t/$f" || { echo "check_ko_emu_ctxreset_1825: FAIL mutant $n: anchor missing in $f"; rm -rf "$d"; exit 1; }
		grep -vF "$pat" "$d/t/$f" > "$d/x" && cp "$d/x" "$d/t/$f"
		if python3 "$d/t/tests/ko_emu_ctxreset_1825.py" >/dev/null 2>&1; then echo "mutant $n ($f): SURVIVED"; else k=$((k + 1)); fi
	done
	rm -rf "$d"
	echo "check_ko_emu_ctxreset_1825: mutants $k/$n killed"
	[ $k = $n ] || { echo "check_ko_emu_ctxreset_1825: FAIL"; exit 1; }
fi
echo "check_ko_emu_ctxreset_1825: ok"
