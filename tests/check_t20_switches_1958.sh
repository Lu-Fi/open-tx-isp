#!/bin/sh
# openimp #1958: the T10/T20 bring-up switches are constants in a release build (parameters only with TX_ISP_TRACE=y),
# and no lifted text sits under "#if 0".  --mutate: every switch turned back into a plain parameter must be found.
set -e
H=$(cd "$(dirname "$0")" && pwd)
FW=$H/../driver/t20/tx_isp_t20_firmware.c
CORE=$H/../driver/t20/sdk/source/apical-isp/tx-isp-core.c
exec python3 - "$FW" "$CORE" "$1" <<'PY'
import re, sys
fw, core = open(sys.argv[1]).read(), open(sys.argv[2]).read()
SW = {'t20_irq_allow_mask': '0xffffU', 't20_frame_end_stage': '9U', 't20_fsm_irq_allow_mask': '0xffU',
      't20_fsm_event_allow_mask': '0x3fffU', 't20_cmos_irq_stage': '9U', 't20_simple_awb_static_only': 'false'}
def check(s):
    bad = ['%s is writable in a release build' % n for n, v in SW.items()
           if not re.search(r'#ifdef TX_ISP_NO_TRACE\n#define %s %s\b[^\n]*\n#else\n[^#]*module_param\(%s,[^#]*#endif\n' % (n, v, n), s)
           or len(re.findall(r'module_param\(%s,' % n, s)) != 1]
    if re.search(r'^#\s*if\s+0\b', fw, re.M): bad.append('#if 0 block in the firmware file')
    return bad
b = check(fw + core)
if b: print('check_t20_switches_1958: ' + '; '.join(b)); sys.exit(1)
if sys.argv[3:] == ['--mutate']:
    for n, v in SW.items():
        if not check((fw + core).replace('#define %s %s' % (n, v), '#define %s_x %s' % (n, v))): print('mutant survived: ' + n); sys.exit(1)
    print('check_t20_switches_1958: %d mutants die' % len(SW))
print('check_t20_switches_1958: ok')
PY
