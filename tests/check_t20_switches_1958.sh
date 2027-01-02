#!/bin/sh
# openimp #1958: no module parameter of the T10/T20 driver is named in the interrupt or state machine dispatch as a mask or
# stage limit (the bring-up switches are gone), and no lifted text sits under "#if 0".  --mutate: one put back must be found.
# Per-file flags of the objects in sdk/: 3.10 kbuild finds them by the base name, 7.x by the path below $(obj); a line
# with the base name alone does nothing on 7.x (T10 and T20 Kbuild).
set -e
H=$(cd "$(dirname "$0")" && pwd)
FW=$("$H/t20_fw/onefile.sh")
CORE=$("$H/t20_fw/corefile.sh")
exec python3 - "$FW" "$CORE" "$H/../driver/t10/Kbuild" "$H/../driver/t20/Kbuild" "$1" <<'PY'
import re, sys
def kbuild(s):
    path = {o.split('/')[-1]: o for o in re.findall(r'^\s+(\S+/\S+\.o)\b', s, re.M)}
    fl = re.findall(r'^CFLAGS_(\S+\.o) \+= (.*)$', s, re.M)
    bad = ['%s: flags without the 7.x key %s' % (o, path[o]) for o, f in fl if o in path and (path[o], f) not in fl]
    # the units that left sdk/ have one key for both kernels
    bad += ['%s: no -fdata-sections (key %s)' % (u, k) for u in ('vic', 'csi') for k in (u + '.o', 'input/' + u + '.o') if not re.search(r'^CFLAGS_%s \+= -fdata-sections$' % re.escape(k), s, re.M)]
    units = re.findall(r'^\s+tx_isp_t[12]0_\w+\.o\b', s, re.M)
    return bad + ([] if len(path) + len(units) > 25 and len(path) > 15 else ['Kbuild: no object list'])
kb = [open(f).read() for f in sys.argv[3:5]]
fw, core = open(sys.argv[1]).read(), open(sys.argv[2]).read()
SW = ('t20_irq_allow_mask', 't20_frame_end_stage', 't20_fsm_irq_allow_mask',
      't20_fsm_event_allow_mask', 't20_cmos_irq_stage', 't20_simple_awb_static_only')
def check(s):
    bad = ['bring-up switch ' + n for n in re.findall(r'^module_param\((\w+_(?:allow_mask|stage|static_only)),', s, re.M)]
    if re.search(r'^#\s*if\s+0\b', fw, re.M): bad.append('#if 0 block in the firmware file')
    return bad
b = check(fw + core) + [x for k in kb for x in kbuild(k)]
if b: print('check_t20_switches_1958: ' + '; '.join(b)); sys.exit(1)
if sys.argv[5:] == ['--mutate']:
    for n in SW:
        if not check(fw + core + '\nmodule_param(%s, uint, 0644);\n' % n): print('mutant survived: ' + n); sys.exit(1)
    keys = [(k, l) for k in kb for l in re.findall(r'^CFLAGS_(?:sdk/(?!platform)\S+|input/(?!bridge)\S+|vic\.o|csi\.o) \+= .*\n', k, re.M)]
    for k, l in keys:
        if not kbuild(k.replace(l, '')): print('mutant survived: ' + l); sys.exit(1)
    if len(keys) != 14: print('14 flag lines of SDK units expected, %d found' % len(keys)); sys.exit(1)
    print('check_t20_switches_1958: %d mutants die' % (len(SW) + len(keys)))
print('check_t20_switches_1958: ok')
PY
