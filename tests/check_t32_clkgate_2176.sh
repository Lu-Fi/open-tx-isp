#!/bin/sh
# check_t32_clkgate_2176.sh [driver dir]   (Lu-Fi/openimp #2176)
# T32 / T33: the open fails when a clock does not start, the last close puts the CSI host down like the vendor slake,
# and module load / unload touch no ISP register (clock gated).  Real functions on the host; every mutant must fail.
D=${1:-$(dirname "$0")/../driver}; c=$D/t32/tx_isp_t32_core.c; h=$D/t32/tx_isp_t32_hw.c; N=t32_clkgate_2176
CC=${CC:-cc}; HOST=$(dirname "$0")/t32_clkgate_2176_host.c
[ -f "$c" ] && [ -f "$h" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <core.c> <hw.c> <tag>; rc 2 = does not build
	{ grep '^static DEFINE_MUTEX(t32_open_lock)' "$1"
	body "$1" 'static int t32_clks_activate('; body "$1" 'static void t32_clks_deactivate('; body "$1" 'static int t32_isp_open('
	body "$2" 'void t32_hw_csi_slake('; } >"$T/bodies.h"
	$CC -O1 -w -I"$T" "$HOST" -o "$T/$3" 2>"$T/$3.err" || return 2
	timeout 10 "$T/$3" >"$T/$3.log" 2>&1 || return 1
	# load: no register access; unload: only behind the clock check; the slake runs before the clocks stop
	! body "$2" 'int t32_hw_init(' | grep -qE 'isp_wr|isp_rd|_vic_wr|writel|readl' || return 1
	body "$2" 'void t32_hw_exit(' | grep -q '^	regs = t32_core_clk_active();' || return 1
	body "$2" 'void t32_hw_exit(' | awk '/^	if \(regs\)/ {r = 1} /^	}|^		t32_hw_csi_slake/ {if (/slake/ && !r) b = 1; r = 0}
		/isp_wr|_vic_wr|writel|t32_hw_stream_off|t32_stats_off/ && !r {b = 1} END {exit b}' || return 1
	body "$2" 'static inline bool t32_msca_regs_live(' | grep -q '^	return t32_core_clk_active();' || return 1
	body "$1" 'static int t32_isp_release(' | awk '/t32_hw_csi_slake\(\)/ {s = NR} /t32_clks_deactivate\(\)/ {k = NR} END {exit !(s && s < k)}'
}
run "$c" "$h" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <c|h> <sed>
	n=$((n + 1)); cp "$c" "$T/c.c"; cp "$h" "$T/h.c"; sed -i "$3" "$T/$2.c"
	cmp -s "$c" "$T/c.c" && cmp -s "$h" "$T/h.c" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/c.c" "$T/h.c" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut ignore-error c '/^static int t32_clks_activate/,/^}/s/^			return ret;/			return 0;/'
mut leave-on c '/^static int t32_clks_activate/,/^}/s/while (i-- > 0)/while (0)/'
mut one-more c '/^static int t32_clks_activate/,/^}/s/while (i-- > 0)/for (i++; i-- > 0;)/'
mut open-ok c '/^static int t32_isp_open/,/^}/s/	return ret;/	return 0;/'
mut user-left c '/^static int t32_isp_open/,/^}/s/if (!t32_clk_users) {/if (!t32_clk_users++) {/;/^static int t32_isp_open/,/^}/s/	t32_clk_users++;//'
mut slake-late c '/t32_hw_csi_slake();/d'
mut slake-idle h '/^void t32_hw_csi_slake/,/^}/s/ || !csi_reset_done//'
mut slake-shutdownz h '/^void t32_hw_csi_slake/,/^}/s/	writel(0, csi_base + 0x08);//'
mut slake-again h '/^void t32_hw_csi_slake/,/^}/s/	csi_reset_done = 0;//'
mut exit-gated h '/^void t32_hw_exit/,/^}/s/	regs = .*/	regs = 1;/'
mut init-write h '/^int t32_hw_init/,/^}/s/^	rcfg_pa = .*/&	isp_wr(T32_INT_EN, 0);/'
echo "$N: PASS ($n mutants killed)"
