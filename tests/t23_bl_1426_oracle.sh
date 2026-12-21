#!/bin/sh
# t23_bl_1426_oracle.sh: openimp #1426 in Unicorn (tools/ko_emu/t33_binoracle.py): vendor tx-isp-t23.ko vs our
# ivdc_core_ops_init (0xc3f0: beqzl NULL / IS_ERR checks of ctx and ctx+212).  Specs t23_bl_1426{,b,c}.spec.
# (The lifted apical_isp_autozoom_s_attr copy was unreached - AutoZoom runs through t23x_autozoom_set - and is
# removed, #1648.)  Needs T23_OEM_KO, T23_CORE_O (tests/t23_core_o.sh, plain Kbuild flags) and python3 unicorn +
# pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T23_OEM_KO:-}" ] || [ ! -r "${T23_CORE_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t23_bl_1426_oracle: SKIP (T23_OEM_KO / T23_CORE_O / python3 unicorn+pyelftools missing)"
	[ -z "${T23_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
for s in t23_bl_1426.spec t23_bl_1426b.spec t23_bl_1426c.spec; do
	python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T23_OEM_KO" "$T23_CORE_O" "$H/$s" --n "${N:-2000}" || { echo "t23_bl_1426_oracle: FAIL ($s)"; exit 1; }
done
echo "t23_bl_1426_oracle: ok"
