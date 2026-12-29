#!/bin/sh
# openimp #1958: the T10/T20 bring-up switches are constants in a release build (parameters only with TX_ISP_TRACE=y),
# and no lifted text sits under "#if 0".  --mutate: every switch turned back into a plain parameter must be found.
# Per-file flags of the objects in sdk/: 3.10 kbuild finds them by the base name, 7.x by the path below $(obj); a line
# with the base name alone does nothing on 7.x (T10 and T20 Kbuild).
set -e
H=$(cd "$(dirname "$0")" && pwd)
FW=$H/../driver/t20/tx_isp_t20_firmware.c
CORE=$H/../driver/t20/sdk/source/apical-isp/tx-isp-core.c
exec python3 - "$FW" "$CORE" "$H/../driver/t10/Kbuild" "$H/../driver/t20/Kbuild" "$1" <<'PY'
import re, sys
def kbuild(s):
    path = {o.split('/')[-1]: o for o in re.findall(r'^\s+(\S+/\S+\.o)\b', s, re.M)}
    fl = re.findall(r'^CFLAGS_(\S+\.o) \+= (.*)$', s, re.M)
    bad = ['%s: flags without the 7.x key %s' % (o, path[o]) for o, f in fl if o in path and (path[o], f) not in fl]
    return bad + ([] if len(path) > 20 else ['Kbuild: no object list'])
kb = [open(f).read() for f in sys.argv[3:5]]
fw, core = open(sys.argv[1]).read(), open(sys.argv[2]).read()
SW = {'t20_irq_allow_mask': '0xffffU', 't20_frame_end_stage': '9U', 't20_fsm_irq_allow_mask': '0xffU',
      't20_fsm_event_allow_mask': '0x3fffU', 't20_cmos_irq_stage': '9U', 't20_simple_awb_static_only': 'false'}
def check(s):
    bad = ['%s is writable in a release build' % n for n, v in SW.items()
           if not re.search(r'#ifdef TX_ISP_NO_TRACE\n#define %s %s\b[^\n]*\n#else\n[^#]*module_param\(%s,[^#]*#endif\n' % (n, v, n), s)
           or len(re.findall(r'module_param\(%s,' % n, s)) != 1]
    if re.search(r'^#\s*if\s+0\b', fw, re.M): bad.append('#if 0 block in the firmware file')
    return bad
b = check(fw + core) + [x for k in kb for x in kbuild(k)]
if b: print('check_t20_switches_1958: ' + '; '.join(b)); sys.exit(1)
if sys.argv[5:] == ['--mutate']:
    for n, v in SW.items():
        if not check((fw + core).replace('#define %s %s' % (n, v), '#define %s_x %s' % (n, v))): print('mutant survived: ' + n); sys.exit(1)
    keys = [(k, l) for k in kb for l in re.findall(r'^CFLAGS_sdk/(?!platform)\S+ \+= .*\n', k, re.M)]
    for k, l in keys:
        if not kbuild(k.replace(l, '')): print('mutant survived: ' + l); sys.exit(1)
    if len(keys) != 10: print('10 sdk/ flag lines expected, %d found' % len(keys)); sys.exit(1)
    print('check_t20_switches_1958: %d mutants die' % (len(SW) + len(keys)))
print('check_t20_switches_1958: ok')
PY
