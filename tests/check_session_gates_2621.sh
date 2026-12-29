#!/bin/sh
# check_session_gates_2621.sh [--mutate] [driver]   (Lu-Fi/openimp #2621)
# T41 and T33: "only when changed" gates in front of blocks that are rebuilt per session.  #1462 / #1454 reopened the stock gates;
# these three are ours and stayed closed when a session started on the values of the last one:
#   T41 t41_safe_gain_last_q16 (GIB, DMSC, LSC, TMO, YDNS, SDNS) and vae_ev_last_* (CCM, BCSH), the fan-out of t41_vae_calc_process;
#   T33 ct_last (CCM, BCSH, CLM) in the AWB work.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver}; N=check_session_gates_2621
[ -f "$d/t41/tx_isp_t41_vae.h" ] && [ -f "$d/t33/tx_isp_t33_awbc.c" ] || { echo "usage: $0 [--mutate] [driver]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" '!p&&index($0,h)==1{b="";p=1} p==1{b=b $0 "\n"; if(/;$/){p=0} else if(/^\{/){p=2; printf "%s",b; next}} p==2{print} p==2&&/^}[ \t]*$/{exit}' "$1"; }
cc_run() { ${HOSTCC:-cc} -std=gnu11 -O1 -w -fno-strict-aliasing "$1" -I"$T" -o "$T/host" "$h/session_gates_2621_host.c" 2> "$T/err" || { grep -m5 error "$T/err"; return 3; }; timeout 20 "$T/host"; }
t41() { # recovered.c vae.h
	{
		grep '^#define T41_GATE_' "$1"
		grep '^static unsigned int t41_tgain_keep;\|^static unsigned long t41_gate_stale;' "$1"
		fn "$1" 'static inline bool t41_gate_take('
		grep '^static u32 vae_ev_last_lo\|^static unsigned int t41_vae_colour_ev ' "$2"
		fn "$2" 'static void t41_vae_colour_ev_update('
	} > "$T/sg.inc"
	fn "$1" 'int64_t tisp_init(' | awk '/^#undef T41_INIT2/ {p = 1; next} p && /Match the working T40 lifecycle/ {exit} p' > "$T/sg_init.inc"
	fn "$2" 'int32_t t41_vae_calc_process(' | awk '/if \(\(t41_safe_gain_fanout_mask & 0x3fU\) &&/ {p = 1} p {print} p && /;$/ {exit}' > "$T/sg_gain.inc"
	[ -s "$T/sg_init.inc" ] && [ -s "$T/sg_gain.inc" ] || { echo "T41 code not found"; return 3; }
	cc_run -DT41
}
t33() { # awbc.c
	fn "$1" 'int t33_awbc_attach(' | awk '/if \(!t33_tgain_keep\)$/ {print; getline; print}' > "$T/sg_init.inc"
	awk '/^	if \(o->ct != ct_last\) \{/ {p = 1} p {print} p && /^	}/ {exit}' "$1" > "$T/sg_ct.inc"
	[ -s "$T/sg_init.inc" ] && [ -s "$T/sg_ct.inc" ] || { echo "T33 code not found"; return 3; }
	cc_run -DT33
}
rc=0
t41 "$d/t41/tx_isp_t41_recovered.c" "$d/t41/tx_isp_t41_vae.h" || rc=1
t33 "$d/t33/tx_isp_t33_awbc.c" || rc=1
[ $rc = 0 ] || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while IFS='@' read -r soc file m; do
	cp "$d/t41/tx_isp_t41_recovered.c" "$d/t41/tx_isp_t41_vae.h" "$d/t33/tx_isp_t33_awbc.c" "$T/"
	sed "$m" "$d/$soc/$file" > "$T/$file"
	cmp -s "$d/$soc/$file" "$T/$file" && { echo "mutation does not apply: $m"; exit 1; }
	if [ "$soc" = t41 ]; then (t41 "$T/tx_isp_t41_recovered.c" "$T/tx_isp_t41_vae.h"); else (t33 "$T/tx_isp_t33_awbc.c"); fi > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'EOF'
t41@tx_isp_t41_recovered.c@s/^        WRITE_ONCE(t41_safe_gain_last_q16, ~0U);//
t41@tx_isp_t41_recovered.c@s/^        set_bit(__ffs(T41_GATE_CEV), &t41_gate_stale);//
t41@tx_isp_t41_recovered.c@s/^    if (!t41_tgain_keep && channel == 0) {/    if (channel == 0) {/
t41@tx_isp_t41_recovered.c@s/^    if (!t41_tgain_keep && channel == 0) {/    if (!t41_tgain_keep) {/
t41@tx_isp_t41_vae.h@s/!(channel == 0 && t41_gate_take(T41_GATE_CEV)) && //
t33@tx_isp_t33_awbc.c@s/^		ct_last = 0;.*/		;/
t33@tx_isp_t33_awbc.c@s/^		ct_last = o->ct;/		;/
EOF
echo "$N: $k/$k mutations killed"
