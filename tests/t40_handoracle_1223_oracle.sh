#!/bin/sh
# t40_handoracle_1223_oracle.sh: openimp #539, T40 proof-gap review 2026-12-23 ("unclear" rows): the vendor
# tx-isp-t40.ko vs ours in Unicorn (tools/ko_emu/t33_binoracle.py) with the hand state specs
# tools/ko_emu/hand_t40/<function>.spec for
#   frame_chan_event            tx_isp_core_probe                 ISPAWBInterpolation1
#   Tiziano_Awb_Ct_Cal          Tiziano_Awb_Ct_Detect_GrayWorld   Tiziano_Awb_Ct_Detect_GrayWorld_mode
# Each function must be equal in every case and reach the listed number of vendor branch directions (the ones left
# out are named in the spec: they cannot run).  ispcore_core_ops_init.spec (acceptance test of openimp #1737) traps
# its callees, so it runs on the no-IPA object T40_RECOVERED_NOINL_O (tests/t40_recovered_o.sh --noinline): in the
# plain Kbuild object GCC folds the tisp_sec_init failure branch (our tisp_sec_init always returns 0) and the trap's
# answer is never tested (16 false differences, openimp #1888).
# Needs T40_OEM_KO, T40_RECOVERED_O (tests/t40_recovered_o.sh), T40_RECOVERED_NOINL_O and python3 unicorn +
# pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_handoracle_1223_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_O / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
bad=0
run() { # function, branch directions that must run / all, [object: default the plain Kbuild object]
	out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "${3:-$T40_RECOVERED_O}" \
		"$H/../tools/ko_emu/hand_t40/$1.spec" --n "${N:-300}" --cov 2>&1) ||
		{ echo "t40_handoracle_1223_oracle: FAIL $1"; echo "$out" | grep -v '^MISMATCH' | tail -4; echo "$out" | grep -m2 '^MISMATCH' | cut -c1-400; bad=1; return; }
	echo "$out" | grep -q "^coverage $1: $2 branch directions" ||
		{ echo "t40_handoracle_1223_oracle: FAIL $1 coverage, want $2"; echo "$out" | grep -m1 "^coverage $1:"; bad=1; return; }
	echo "$out" | grep -q "^FAULTS $1 [1-9]" &&
		{ echo "t40_handoracle_1223_oracle: FAIL $1 has faulting cases"; bad=1; return; }
	echo "$out" | grep '^t33_binoracle:' | sed "s|^|$1 ($2): |"
}
run frame_chan_event 50/52
run tx_isp_core_probe 23/24
run ISPAWBInterpolation1 2/2
run Tiziano_Awb_Ct_Cal 24/30
run Tiziano_Awb_Ct_Detect_GrayWorld 4/4
run Tiziano_Awb_Ct_Detect_GrayWorld_mode 46/46
run ispcore_core_ops_init 97/98 "$T40_RECOVERED_NOINL_O"   # trapped callees: no-IPA object (openimp #1888)
[ $bad = 0 ] || exit 1
echo "t40_handoracle_1223_oracle: ok"
