#!/bin/sh
# check_gate_1462.sh [driver]   (Lu-Fi/openimp#1462, #1454 class on the other SoCs)
# tisp_init rebuilds the gain blocks at their init gain; the last-gain / EV gates of the AE fan-out must be invalidated
# there (default tgain_keep 0), else a stream that stays on the previous stream's gain never refreshes the blocks.
d=${1:-$(dirname "$0")/../driver}
fail=0
body() { awk -v s="$2" 'index($0, s) == 1 && !/;[[:space:]]*$/ {on = 1} on {print} on && /^}[[:space:]]*$/ {exit}' "$1"; }
err() { echo "check_gate_1462: $*"; fail=1; }
# T31
f=$d/t31/tx_isp_tuning.c
[ -f "$f" ] || { echo "check_gate_1462: missing $f" >&2; exit 2; }
grep -q '^static unsigned int t31_tgain_keep;$' "$f" || err "T31 tgain_keep must default to 0"
grep -q '^#define T31_GAIN_NONE	0xffffffffU$' "$f" || err "T31_GAIN_NONE must be 0xffffffff (gains are << 6)"
body "$f" 'int tisp_init(void *sensor_info_arg' | grep -A4 'if (!t31_tgain_keep) {' > /tmp/gate1462.$$
for w in 'total_gain_old = T31_GAIN_NONE;' 'again_old = T31_GAIN_NONE;' 't31_ev_stale = true;'; do
	grep -qF "$w" /tmp/gate1462.$$ || err "T31 tisp_init does not reset: $w"
done
rm -f /tmp/gate1462.$$
body "$f" 'int tisp_ev_update(uint32_t ev' | grep -q 'ev_last\[0\] = ~ev;' || err "T31 tisp_ev_update does not pass a stale EV gate"
body "$f" 'int tisp_init(void *sensor_info_arg' | awk '/tiziano_rdns_init\(\);/ {r = NR} /if \(!t31_tgain_keep\)/ {k = NR} END {exit !(r && k > r)}' ||
	err "T31 gates must be reset after the last block init"
# T41
f=$d/t41/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "check_gate_1462: missing $f" >&2; exit 2; }
grep -q '^static unsigned int t41_tgain_keep;$' "$f" || err "T41 tgain_keep must default to 0"
for p in 'tisp_long_tgain_update:T41_GATE_TG' 'tisp_short_tgain_update:T41_GATE_STG' 'tisp_long_ev_update:T41_GATE_EV' 'tisp_short_ev_update:T41_GATE_SEV'; do
	fn=${p%%:*}; b=${p#*:}
	body "$f" "int32_t $fn(" | grep -q "force_triger == 0 && !t41_gate_take($b)" || err "T41 $fn does not pass a stale gate"
done
body "$f" 'int64_t tisp_init(uint32_t channel, uintptr_t config' | grep -A1 'if (!t41_tgain_keep)$' |
	grep -q 'WRITE_ONCE(t41_gate_stale, T41_GATE_TG | T41_GATE_STG | T41_GATE_EV | T41_GATE_SEV);' || err "T41 tisp_init does not mark the gates stale"
# T21
f=$d/t21/tx_isp_t21_recovered.c
[ -f "$f" ] || { echo "check_gate_1462: missing $f" >&2; exit 2; }
grep -q '^static unsigned int t21_tgain_keep;$' "$f" || err "T21 tgain_keep must default to 0"
grep -q '^#define T21_GAIN_NONE	0xffffffffU$' "$f" || err "T21_GAIN_NONE must be 0xffffffff (gains are << 6)"
body "$f" 'int32_t tisp_init(int32_t *' | awk '/tiziano_af_init\(/ {a = NR} /if \(!t21_tgain_keep\) \{/ {k = NR}
	/total_gain_old = T21_GAIN_NONE;/ {t = NR} /again_old = T21_GAIN_NONE;/ {g = NR} /tisp_event_init\(\);/ {e = NR}
	END {exit !(a && k > a && t == k + 1 && g == k + 2 && e > g)}' || err "T21 tisp_init does not reset the gates after the block inits"
# T23 (OEM AE lift: a fresh streamer session starts on the kept exposure)
f=$d/t23/tx_isp_t23_ae_oem_glue.inc
[ -f "$f" ] || { echo "check_gate_1462: missing $f" >&2; exit 2; }
grep -q '^static unsigned int t23_tgain_keep;$' "$f" || err "T23 tgain_keep must default to 0"
grep -A4 'if (!ret && !resume && !t23_tgain_keep) {' "$f" > /tmp/gate1462.$$
for w in 'memset(oem_total_gain_old, 0xff, sizeof(oem_total_gain_old));' 'memset(oem_again_old, 0xff, sizeof(oem_again_old));' 't23_aelift_ev_seen = false;'; do
	grep -qF "$w" /tmp/gate1462.$$ || err "T23 fresh start does not reset: $w"
done
rm -f /tmp/gate1462.$$
awk '/t23_aelift_state_copy\(false\);/ {c = NR} /if \(!ret && !resume && !t23_tgain_keep\)/ {k = NR} END {exit !(c && k > c)}' "$f" ||
	err "T23 gates must be reset after the AE init / state restore"
# openimp #2708: white balance, T21 colour matrix and the gates of a custom AE library open at the same place
need() { # file function block-start words...
	f=$1 fn=$2 k=$3; shift 3
	blk=$(body "$d/$f" "$fn" | awk -v k="$k" 'index($0, k) {on = 1} on {print} on && /^[[:space:]]*}[[:space:]]*$/ {exit}')
	for w in "$@"; do
		case $blk in *"$w"*) ;; *) err "$f ${fn% *} does not reset: $w (#2708)";; esac
	done
}
need t31/tx_isp_tuning.c 'int tisp_init(void *sensor_info_arg' 'if (!t31_tgain_keep)' 'awb_history_reset = 1;' \
	'ta_custom_ev = 0;' 'ta_custom_tgain = 0;' 'ta_custom_again = 0;'
need t21/tx_isp_t21_recovered.c 'int32_t tisp_init(int32_t *' 'if (!t21_tgain_keep)' 'first_frame = 1;' 'ccm_real.last_ct = 0xffff;'
need t23/tx_isp_t23_core.c 'static void t23_algo_gates_open(void)' '{' 'WRITE_ONCE(t23_algo_ae_ev, 0);' 'WRITE_ONCE(t23_algo_ae_tgain, 0);'
grep -A5 'if (!ret && !resume && !t23_tgain_keep) {' "$d/t23/tx_isp_t23_ae_oem_glue.inc" | grep -q 't23_algo_gates_open();' ||
	err "T23 fresh start keeps the custom AE gates (#2708)"
need t40/tx_isp_t40_recovered.c 'static void t40_session_gates_open(void)' 'mutex_lock(&t40_ae_pass_mutex)' \
	'ta_custom_ev[0] = ta_custom_tgain[0] = ta_custom_again[0] = 0;' 'ta_custom_ev_short[0] = ta_custom_tgain_short[0] = 0;'
need t41/tx_isp_t41_vae.h 'static void t41_custom_ae_gates_open(u32 ch)' 'return;' 'vae_ta_custom_ev[ch] = 0;' \
	'vae_ta_custom_tgain[ch] = 0;' 'vae_ta_custom_again[ch] = 0;' 'vae_ta_custom_ev_short[ch] = 0;' 'vae_ta_custom_tgain_short[ch] = 0;'
body "$d/t41/tx_isp_t41_recovered.c" 'int64_t tisp_init(uint32_t channel, uintptr_t config' | grep -B1 't41_custom_ae_gates_open(channel);' |
	grep -q 'if (!t41_tgain_keep)$' || err "T41 tisp_init keeps the custom AE gates (#2708)"
[ $fail -eq 0 ] && echo "check_gate_1462: ok"
exit $fail
