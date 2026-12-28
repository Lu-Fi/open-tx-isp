#!/bin/sh
# check_t40_lock_order_2120.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2120)
# The T40 stream start / stop, the MSCA programming, and the AE statistics copy run under one lock each,
# and no path takes them the other way round.  Part 1 reads the call graph of the source (t40_lock_order_2120.py), part 2
# runs the owner-aware pipeline lock of the driver with real threads.  Stock: ispcore_video_s_stream and
# csi_video_s_stream (tx-isp-t40.ko) change the stream state under a spinlock, Tzn_Msca_Shd_* use mscaler + 0x740.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}
[ -f "$d/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
run() { # driver directory
	python3 "$h/t40_lock_order_2120.py" "$1" || return 1
	for f in lock unlock; do
		awk -v f="static void t40_pipe_$f(void)" '$0 == f { p = 1 } p { print } p && /^}/ { exit }' "$1/tx_isp_t40_recovered.c"
	done > "$T/lock.inc"
	${HOSTCC:-cc} -O2 -Wall -Werror -pthread -I"$T" -o "$T/host" "$h/t40_pipe_lock_2120_host.c" || return 1
	timeout 15 "$T/host"
}
run "$d" || { echo "check_t40_lock_order_2120: FAIL"; exit 1; }
[ $mut = 1 ] || exit 0
k=0
while IFS='@' read -r file m; do
	rm -rf "$T/m"; mkdir "$T/m"
	cp "$d"/*.h "$d"/*.inc "$d"/*.c "$T/m/"
	sed "$m" "$d/$file" > "$T/m/$file"
	cmp -s "$d/$file" "$T/m/$file" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m") > /dev/null 2>&1 && { echo "mutation survived: $m"; exit 1; }
	k=$((k + 1))
done <<'EOF'
tx_isp_t40_recovered.c@/^static int regtrace_core_event_stream_excl(/,/^}/s/^    t40_pipe_lock();$//
tx_isp_t40_recovered.c@s/^        return regtrace_core_event_stream_excl(pad_arg, 0);/        return regtrace_core_event_stream(pad_arg, 0);/
tx_isp_t40_recovered.c@/^static void regtrace_isp_block_init_workfn(/,/^}/s/^    t40_pipe_lock();.*//
tx_isp_t40_recovered.c@/^static int regtrace_tx_isp_release(/,/^}/s/^        t40_pipe_lock();//
tx_isp_t40_recovered.c@/^static int t40_ccm_attr_set(/,/^}/s/^    mutex_lock(&t40_ccm_attr_lock);/&t40_az_set_excl(0, NULL);/
tx_isp_t40_recovered.c@/^static int regtrace_t40_msca_cfg_program(int trigger_channel,$/,/^}/s/^    spin_lock_irqsave(t40_msca_lock(0), flags);//
tx_isp_t40_recovered.c@/^static int regtrace_t40_msca_cfg_program(int trigger_channel,$/,/^}/s/^        goto out;$/        return ret;/
tx_isp_t40_recovered.c@/^static void t40_isr_frame_use_tick(/,/^}/s/^    spin_lock(.*//
tx_isp_t40_recovered.c@/^static int regtrace_t40_msca_write_work_en(/,/^}/s/^    spin_lock_irqsave(.*//
tx_isp_t40_recovered.c@/^int32_t tisp_ae_main_interrupt_hist(/,/^}/s/^    spin_lock(.*//
tx_isp_t40_recovered.c@s/^    spin_lock_irqsave(&t40_ae_hw_lock, flags);/    local_irq_save(flags);/
tx_isp_t40_recovered.c@/^static void t40_pipe_lock(/,/^}/s/== current/!= current/
tx_isp_t40_recovered.c@/^static void t40_pipe_unlock(/,/^}/s/t40_pipe_depth--;/;/
tx_isp_t40_recovered.c@/^static void t40_pipe_unlock(/,/^}/s/^    WRITE_ONCE(.*//
tx_isp_t40_recovered.c@/^static void t40_pipe_lock(/,/^}/s/^    mutex_lock(.*//
tx_isp_t40_recovered.c@s/^        return t40_s_ctrl_hvflip_excl(vin, tuning, user);/        return t40_s_ctrl_hvflip(vin, tuning, user);/
tx_isp_t40_recovered.c@/^static int t40_s_ctrl_hvflip_excl(/,/^}/s/^    t40_pipe_lock();$//
tx_isp_t40_vawb.h@/^static void t40_ct_ccm(/,/^}/s/^	mutex_lock(.*//
tx_isp_t40_vawb.h@/^static void t40_main_long_ev_update(/,/^}/{/t40_ccm_state_lock/d}
tx_isp_t40_recovered.c@/^static int t40_ccm_attr_to_ccm(/,/^}/{/t40_ccm_state_lock/d}
tx_isp_t40_recovered.c@/^static int t40_ccm_attr_to_ccm(/,/^}/s/^    mutex_unlock(.*//
tx_isp_t40_recovered.c@/^static int32_t t40_ccm_dn_params_refresh(/,/^}/{/t40_ccm_state_lock/d}
tx_isp_t40_draw.h@s/memset(state, 0, 1856)/memset(state, 0, 1860)/
EOF
echo "check_t40_lock_order_2120: $k/$k mutations killed"
