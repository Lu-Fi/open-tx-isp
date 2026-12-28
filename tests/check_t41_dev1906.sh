#!/bin/sh
# check_t41_dev1906.sh [--mutate]   (openimp #1906)
# T41 rows of the reval1224 list (automatic oracle DEVIATION, never proven) against stock tx-isp-t41.ko a7149dfe on a
# valid state: oracle_t41_dev1906.py.  Real faults found there: the VIC interrupt ignored "ae_kthread 1" and the MDMA
# done bits outside the bypass graph (snapraw), and a gamma block with odd tables left the LUT black.
# Source guard + mutants; the oracle needs T41_OEM_KO and T41_NOINL_O (python3 unicorn + pyelftools), else SKIP.
N=check_t41_dev1906; mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
no() { echo "$N: FAIL: $1"; return 1; }
fn() {	# one function on one line, comments out
	awk -v h="$2" 'index($0, h) == 1 && !/;[ \t]*$/ { p = 1 } p { print } p && /^}/ { exit }' "$1" |
		sed 's:/\*[^*]*\*/::g' | tr '\n\t' '  ' | sed 's:/\*[^*]*\*/::g' | tr -s ' '
}
src() {
	b=$(fn "$1" 'int64_t isp_vic_interrupt_service_routine(uintptr_t a0, uint32_t a1, uint32_t a2)')
	case "$b" in *'if (*(uint8_t *)&ae_process_end_flag == 1) { private_complete((struct completion *)&fs_work_comp); *(uint8_t *)&ae_process_end_flag = 0; } else { *(uint8_t *)&vic_start_flag = 1; }'*) ;; *) no "ae_kthread 1: the frame start does not wake the frame worker (stock 0x5440)" || return 1 ;; esac
	case "$b" in *'if ((active0 & 0x10) && ae_kthread_num == 1) {'*'} else if ((active0 & 0x10) && !ae_kthread_num && t41_vic_frame_sync_work > 0) {'*) ;; *) no "the frame-start work must be queued without the AE threads only (stock 0x4d6c)" || return 1 ;; esac
	case "$b" in *' if (active1 & 0x1) { ++*(uint32_t *)(vic + 0x1e0); vic_mdma_irq_function((uintptr_t)vic, 0, 0); } if (active1 & 0x2) { ++*(uint32_t *)(vic + 0x1e4); vic_mdma_irq_function((uintptr_t)vic, 0, 1); }'*) ;; *) no "VIC MDMA done bits (stock 0x5344)" || return 1 ;; esac
	echo "$b" | grep -q 'isp_bypass_graph' && { no "MDMA done bits depend on the bypass graph: snapraw never sees its frame" || return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	T=$(mktemp); trap 'rm -f "$T"' EXIT; k=0
	while read -r e; do
		sed "$e" "$f" > "$T"
		cmp -s "$f" "$T" && { echo "$N: mutant did not apply: $e"; exit 1; }
		src "$T" > /dev/null && { echo "$N: mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/^            \*(uint8_t \*)&vic_start_flag = 1;/            ;/
s/^    } else if ((active0 & 0x10) && !ae_kthread_num/    } else if ((active0 \& 0x10)/
s/^    if (active1 & 0x1) {/    if (isp_bypass_graph \&\& (active1 \& 0x1)) {/
s/^        vic_mdma_irq_function((uintptr_t)vic, 0, 1);/        ;/
M
	echo "$N: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
set -- ; [ -r "${T41_AWB_BIN:-}" ] && set -- --bin "$T41_AWB_BIN"
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_dev1906.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${ORACLE_N:-60}" "$@" 2>&1); rc=$?
k=$(echo "$out" | grep -c ' 0 mismatches$')
[ $rc = 0 ] && [ "$k" = 12 ] || { echo "$out" | tail -8; echo "$N: oracle FAIL (rc $rc, $k of 12 functions equal)"; exit 1; }
echo "$N: oracle ok (stock == ours, $k functions)"
