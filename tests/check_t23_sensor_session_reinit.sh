#!/bin/sh
# check_t23_sensor_session_reinit.sh [driver/t23]   (Lu-Fi/openimp#1014)
# Stock T23 1.3.0 (tx-isp-t23.ko 7695c89c) brings the sensor up again for every IMP session (mode table written
# again, sensor silent on I2C between two streamer runs) and nothing sends the old exposure back: tiziano_ae_init
# (0x49b08) writes _ae_result to the sensor only with ta_custom_en == 1 (bne at 0x49c9c).  The open driver must
# (1) arm a one-shot sensor re-init on the first /dev/tx-isp open of a session, (2) consume it in the sensor core
# init before the "initialized" early return, not while the sensor streams, (3) clear the lifted AE's latched
# exposure on a new session so no exposure replay follows the stream on.
d=${1:-$(dirname "$0")/../driver/t23}
g=$d/tx_isp_t23_ae_oem_glue.inc; c=$d/tx_isp_t23_core.c
[ -f "$g" ] && [ -f "$c" ] || { echo "usage: $0 [driver/t23]" >&2; exit 2; }
fail=0
grep -q 'static bool regtrace_t23_sensor_session_reinit = true;' "$c" || { echo "check_t23_sensor_session_reinit: default must be 1 (stock)"; fail=1; }
blk=$(awk '/^static int regtrace_tx_isp_open\(/{on=1} on{print} on&&/^}/{exit}' "$c")
echo "$blk" | grep -q 'regtrace_t23_sensor_session_pending = true;' || { echo "check_t23_sensor_session_reinit: first open does not arm the sensor re-init"; fail=1; }
ini=$(awk '/^static int regtrace_t23_call_sensor_core_init\(/{on=1} on{print} on&&/^}/{exit}' "$c")
echo "$ini" | awk '/sensor_session_pending = false/{p=NR} /!regtrace_t23_sensor_streaming/{s=NR} /if \(regtrace_t23_sensor_initialized\)$/{i=NR} END{exit !(p && s && i && p < i && s < i)}' ||
  { echo "check_t23_sensor_session_reinit: core init must consume the one-shot (not while streaming) before the initialized return"; fail=1; }
ses=$(awk '/^static void t23_aelift_session_open\(/{on=1} on{print} on&&/^}/{exit}' "$g")
echo "$ses" | grep -q 't23_aelift_it = 0;' && echo "$ses" | grep -q 't23_aelift_again = 0;' ||
  { echo "check_t23_sensor_session_reinit: a new session must drop the latched exposure (no replay after stream on)"; fail=1; }
[ $fail -eq 0 ] && echo "check_t23_sensor_session_reinit: OK"
exit $fail
