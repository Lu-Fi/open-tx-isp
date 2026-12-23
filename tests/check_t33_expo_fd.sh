#!/bin/sh
# check_t33_expo_fd.sh [driver]   (Lu-Fi/openimp#1333)
# The T33 AE must hand the sensor exposure over where the module vendor tx-isp-t33.ko (3028d4ac) does:
# sensor_set_integration_time / sensor_set_analog_gain only queue the packed word (core sensor control
# entry 6, +1348 / +1352); ispcore_irq_fd_work0 (0x102f40, queued at the ISP frame done) sends it when the
# sensor attribute expo_fs (+256) is 0, ispcore_irq_fs_work0 (0x102800, VIC frame start) when it is 1.
d=${1:-$(dirname "$0")/../driver}
ae=$d/t33/tx_isp_t33_aec.c; hw=$d/t32/tx_isp_t32_hw.c; co=$d/t32/tx_isp_t32_core.c
for f in "$ae" "$hw" "$co"; do [ -f "$f" ] || { echo "usage: $0 [driver]" >&2; exit 2; }; done
fail=0
body() { awk -v s="$2" 'index($0, s) == 1 {on = 1} on {print} on && /^}/ {exit}' "$1"; }
need() { echo "$1" | grep -q -- "$2" || { echo "check_t33_expo_fd: $3"; fail=1; }; }
w=$(body "$ae" 'static void aec_work_fn(')
echo "$w" | grep -q 't32_core_sensor_expo' && { echo "check_t33_expo_fd: the AE work writes the sensor directly (must queue)"; fail=1; }
need "$w" 'aec_expo_queue(packed, first);' 'the AE work does not queue the exposure'
x=$(body "$ae" 'static void aec_expo_work_fn(')
need "$x" 't32_core_sensor_expo(v)' 'the exposure work does not send the queued word'
x=$(body "$ae" 'void t33_aec_frame_done(')
need "$x" 't32_core_sensor_expo_fs() == 0' 'frame-done send is not gated on expo_fs 0 (vendor fd_work0 0x103090)'
x=$(body "$ae" 'void t33_aec_frame_start(')
need "$x" 't32_core_sensor_expo_fs() == 1' 'frame-start send is not gated on expo_fs 1 (vendor fs_work0 0x102924)'
x=$(body "$co" 'int t32_core_sensor_expo_fs(')
need "$x" 'attr + 0x100' 'expo_fs is not the sensor attribute word +256'
i=$(awk '/if \(sta & 1\) \{/ {on = 1} on {print} on && /^#else/ {exit}' "$hw")
need "$i" 't33_aec_frame_done();' 'the ISP frame done does not kick the T33 exposure (vendor fd_work0)'
v=$(body "$hw" 'static irqreturn_t t32_vic_irq(')
need "$v" 't33_aec_frame_start();' 'the VIC frame start does not kick the T33 exposure (expo_fs 1)'
x=$(body "$ae" 'void t33_aec_detach(')
c=$(echo "$x" | grep -n 'cancel_work_sync(&aec_work);' | head -1 | cut -d: -f1)
k=$(echo "$x" | grep -n 'cancel_work_sync(&aec_expo_work);' | head -1 | cut -d: -f1)
if [ -z "$c" ] || [ -z "$k" ] || [ "$c" -ge "$k" ]; then echo "check_t33_expo_fd: detach must cancel the exposure work after the AE work"; fail=1; fi
[ $fail -eq 0 ] && echo "check_t33_expo_fd: ok"
exit $fail
