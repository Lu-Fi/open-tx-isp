#!/bin/sh
# t41_ev13_1432_oracle.sh: openimp #1432 in Unicorn (tools/ko_emu/oracle_t41_ev13_1432.py): vendor tx-isp-t41.ko
# tisp_tmo_timeratio_curve_adjust / tisp_tmo_ev_interp / tisp_tmo_detailen_ev_interp / tisp_wdr_params_hard_refresh /
# tisp_wdr_interrupt_static vs ours, N cases (default 2000) incl. the TMO blocks of the T41 tuning bins (T41_BINS
# dir), full vendor coverage.  Needs T41_OEM_KO, T41_RECOVERED_O (tx_isp_t41_recovered.o of this tree, Kbuild
# flags) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t41_ev13_1432_oracle: SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T41_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t41_ev13_1432.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-2000}" \
	${T41_BINS:+--bins "$T41_BINS"} --quiet || { echo "t41_ev13_1432_oracle: FAIL"; exit 1; }
echo "t41_ev13_1432_oracle: ok"
