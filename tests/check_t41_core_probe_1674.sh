#!/bin/sh
# check_t41_core_probe_1674.sh [--mutate]   (openimp #1674, #539)
# T41 tx_isp_core_probe: the lifted head (core allocation, subdev init, locks) is readable C rebuilt from the stock
# tx-isp-t41.ko (0x739d0).  The lift returned the isp_printf result instead of -ENOMEM when the core allocation
# failed; the tuning-init failure path lacked the stock ispcore_slake_module call for a core state >= 2.
# Source guard on driver/t41/tx_isp_t41_recovered.c (stock facts), --mutate: every source mutant must fail.
# Behaviour proof: tools/ko_emu/oracle_t41_core_probe.py (Unicorn, stock instructions vs our object: return value,
# ordered callees, core device, channel table, pads) when T41_OEM_KO and T41_RECOVERED_O are set.
# No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
[ -r "$f" ] || { echo "check_t41_core_probe_1674: $f not readable"; exit 1; }
# src: source text on stdin -> 0 when every stock fact is present
src() {
	body=$(awk '/^int tx_isp_core_probe\(struct platform_device \*pdev\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t41_core_probe_1674: tx_isp_core_probe not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t41_core_probe_1674: $what"; r=1; }
	done <<'LIST'
1@core device is not 880 bytes, GFP 0x24000c0@char *core = private_kmalloc(880, 0x24000c0);
1@core device is not cleared@memset(core, 0, 880);
1@allocation failure does not print line 3513@isp_printf(2, t41_pf_202, t41_pf_201, 3513, t41_pf_201, 3513);
2@allocation / subdev failure does not return -ENOMEM (stock li s3,-12)@return -ENOMEM;
1@subdev init does not get core_subdev_ops@if (tx_isp_subdev_init(pdev, core, &core_subdev_ops)) {
1@subdev failure does not print line 3523 with the board bytes 2 and 3@isp_printf(2, t41_pf_203, t41_pf_201, 3523, t41_pf_201, 3523, board[2], board[3]);
4@an error path does not free the core device (4 expected)@private_kfree(core);
1@spin lock is not at +276@private_spin_lock_init((int32_t *)(core + 276));
1@mutex is not at +280@private_raw_mutex_init((struct mutex *)(core + 280), LC189, NULL);
1@tuning failure lacks the stock slake call for state >= 2@if (*(int32_t *)(core + 296) >= 2)      /* stock 0x73e90..0x73ea8 */
1@tuning failure does not call ispcore_slake_module@ispcore_slake_module((uintptr_t)core);
LIST
	[ "$(printf '%s\n' "$body" | grep -c 'goto \|return (int)v0;')" = 0 ] || { echo "check_t41_core_probe_1674: lifted goto / return (int)v0 is back"; r=1; }
	return $r
}
src < "$f" || exit 1
echo "check_t41_core_probe_1674: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t41_core_probe_1674: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t41_core_probe_1674: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
/openimp #1674: the lift returned/s/return -ENOMEM;/return 0;      /
s/private_kmalloc(880, 0x24000c0)/private_kmalloc(876, 0x24000c0)/
s/3523, t41_pf_201, 3523, board\[2\], board\[3\]/3523, t41_pf_201, 3523, board[3], board[2]/
s/(int32_t \*)(core + 276)/(int32_t *)(core + 272)/
s/if (\*(int32_t \*)(core + 296) >= 2) /if (*(int32_t *)(core + 296) >= 3) /
/^int tx_isp_core_probe(struct platform_device \*pdev)$/,/^}/s/^        private_kfree(core);$/        ;/
MUT
	echo "check_t41_core_probe_1674: $k/$k source mutations killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_core_probe_1674: oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t41_core_probe.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-600}" 2>&1 | tail -1)
case "$out" in *" 0 mismatches "*"never run: -"*) ;; *) echo "$out"; echo "check_t41_core_probe_1674: oracle FAIL"; exit 1;; esac
echo "check_t41_core_probe_1674: oracle ok (stock == ours, all stock instructions run)"
