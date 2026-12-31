#!/bin/sh
# check_t30_ae_default_2052.sh [driver/t30]   (Lu-Fi/openimp #2052)
# The vendor AE graph is the T30 default. Guards:
#  1. simple_3a has no initialiser (false) and is load-time only;
#  2. firmware source 7 (frame start) is dispatched to the CMOS FSM with the vendor AE;
#  3. the exposure ring moves once per frame: the compact AE's own ring step runs with simple_3a=1 only
#     (cmos_fsm_process_interrupt(7) moves it with the vendor AE, OEM 0x2523c);
#  4. compact-AE state reaches the ISP (0x1a0) and the histogram work only with simple_3a=1.
d=${1:-$(dirname "$0")/../driver/t30}
f=$d/tx_isp_t30_recovered.c
[ -f "$f" ] || { echo "usage: $0 [driver/t30]" >&2; exit 2; }
fail=0
bad() { echo "check_t30_ae_default_2052: $1"; fail=1; }
grep -qx 'static bool simple_3a;' "$f" || bad "the vendor AE is not the default"
grep -qx 'module_param(simple_3a, bool, 0444);' "$f" || bad "simple_3a is not load-time only"
fn() { awk -v s="$1" '!on && index($0, s) == 1 && $0 !~ /;$/ {on=1} on {print} on && /^}/ {exit}' "$f"; }
D=$(fn 'static void tx_isp_t30_dispatch_firmware_irqs(')
echo "$D" | grep -A1 'if (!simple_3a)' | grep -q 'recovered_sources |= BIT(7);' || bad "source 7 not dispatched with the vendor AE"
[ "$(grep -c '^	*tx_isp_t30_frame_start_ring();' "$f")" = 1 ] || bad "expected one caller of the compact ring step"
echo "$D" | grep -A1 'if (simple_3a && (status & BIT(7)))' | grep -q 'tx_isp_t30_frame_start_ring();' || bad "the exposure ring moves twice per frame with the vendor AE"
C=$(fn 'uint32_t cmos_fsm_process_interrupt(')
[ "$(echo "$C" | grep -c 'cmos_move_exposure_history(cmos_words);')" = 1 ] || bad "cmos FSM source 7 does not move the ring once"
echo "$C" | grep -A1 'if (simple_3a)' | grep -q 'tx_isp_t30_simple_3a.isp_digital_gain_log2' || bad "0x1a0 takes the compact gain with the vendor AE"
fn 'int32_t AE_fsm_process_interrupt(' | awk '/if \(simple_3a\)/{s=1} /queue_work/{q=s} /^	}/{s=0} /^	ae_read_full_histogram_data\(ctx\);/{r=!s} END{exit !(q && r)}' || bad "AE interrupt path"
[ $fail = 0 ] && echo "check_t30_ae_default_2052: ok"
exit $fail
