#!/bin/sh
# check_t41_awb_ev_2669.sh [--mutate]   (openimp #2669)
# The T41 frame worker must hand the white balance the same plain exposure value (integration x linear gain) as every other
# block: stock tisp_awb_ev_update 0x321c8 shifts the event EV right by 10.  With the AE precision still in it the value was
# 1024 times too large.  Source guard + mutants; the oracle (stock event path against t41_tmo_workfn) needs T41_OEM_KO and
# T41_NOINL_O (python3 unicorn + pyelftools), else SKIP.
N=check_t41_awb_ev_2669; mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
src() {
	b=$(awk 'index($0, "static void t41_tmo_workfn(struct work_struct *work)") == 1 && !/;[ \t]*$/ { p = 1 } p { print } p && /^}/ { exit }' "$1" | tr '\n\t' '  ' | tr -s ' ')
	case "$b" in *'shift = READ_ONCE(t41_ae_ev_shift);'*'ev_plain64 = shift < 32 ? exposure >> shift : 0; ev_plain = min_t(uint64_t, ev_plain64, UINT_MAX);'*'t41_native_awb_exposure(gain, ev_plain));'*) return 0 ;; esac
	echo "$N: FAIL: the AWB does not get the plain EV (stock 0x321e8)"; return 1
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	T=$(mktemp); trap 'rm -f "$T"' EXIT; k=0
	while read -r e; do
		sed "/^static void t41_tmo_workfn(struct work_struct \*work)\$/,/^}/ $e" "$f" > "$T"
		cmp -s "$f" "$T" && { echo "$N: mutant did not apply: $e"; exit 1; }
		src "$T" > /dev/null && { echo "$N: mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/awb_exposure(gain, ev_plain)/awb_exposure(gain, exposure)/
s/awb_exposure(gain, ev_plain)/awb_exposure(ev_plain, gain)/
s/exposure >> shift/exposure/
M
	echo "$N: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_awb_ev.py" "$T41_OEM_KO" "$T41_NOINL_O" 2>&1); rc=$?
[ $rc = 0 ] || { echo "$out" | tail -8; echo "$N: oracle FAIL (rc $rc)"; exit 1; }
echo "$N: oracle ok ($(echo "$out" | tail -1))"
