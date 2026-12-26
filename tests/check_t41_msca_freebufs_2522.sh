#!/bin/sh
# check_t41_msca_freebufs_2522.sh [--mutate]   (openimp #2522)
# Freeing the buffers of an output clears its two MSCA address FIFOs (0xf019c / 0xf01a0 + index * 0x100): an entry
# left at stream-off got the first frame of the next format (device T41 .34: 18 of 20 format changes).  The done
# FIFOs (0xf01a4 / 0xf01a8, stock 0x705d0 clears them too) stay out: SoC hang at the next output start.
# Source guard + mutants; oracle_t41_freebufs_2522.py with T41_OEM_KO / T41_NOINL_O (unicorn, pyelftools), else SKIP.
mut=0; [ "$1" = "--mutate" ] && mut=1
N=check_t41_msca_freebufs_2522
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
src() {
	b=$(awk '/^int ispcore_frame_channel_freebufs\(.*\{$/{p=1} p{print} p&&/^}/{exit}' "$1" | tr -d '\n' | tr -s ' \t' ' ')
	case "$b" in
	*'if ((int32_t)channel->output_index < 3) { if (t41_msca_freebufs_fifo_clear > 0) { tisp_channel_main_fifo_clear(channel->index); } else { system_reg_write((channel->index << 8) + 0x0f019cU, 1); system_reg_write((channel->index << 8) + 0x0f01a0U, 1); } }'*'private_spin_unlock_irqrestore('*) ;;
	*) echo "$N: FAIL (the address FIFOs, and only they, are cleared under the lock)"; return 1 ;;
	esac
	grep -q '^static int t41_msca_freebufs_fifo_clear;$' "$1" || { echo "$N: FAIL (the whole stock clear must be off by default)"; return 1; }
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
/(channel->index << 8) + 0x0f019cU, 1/d
/(channel->index << 8) + 0x0f01a0U, 1/d
s/(channel->index << 8) + 0x0f01a0U, 1/(channel->index << 8) + 0x0f01a4U, 1/
s/^static int t41_msca_freebufs_fifo_clear;/static int t41_msca_freebufs_fifo_clear = 1;/
s/if ((int32_t)channel->output_index < 3) {/if (0) {/
M
	echo "$N: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
[ -r "${T41_NOINL_O:-}" ] && "$PY" -c "import unicorn, elftools" 2>/dev/null ||
	{ echo "$N: source ok, oracle SKIP (T41_NOINL_O / python3 unicorn+pyelftools)"; exit 0; }
V=-; [ -r "${T41_OEM_KO:-}" ] && V=$T41_OEM_KO
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_freebufs_2522.py" "$V" "$T41_NOINL_O" 2>&1 | tail -3)
echo "$out" | grep -q ' 0 mismatches$' || { echo "$N: oracle FAIL: $out"; exit 1; }
echo "$N: ok ($out)"
