#!/usr/bin/env python3
"""Guards for openimp #1225 (T23 tparams defaults) and #1226 (T31 ctrl +0x30).

#1225: T23 tparams built-in defaults 0x4000..0x130ff + 949 relocated
directory pointers as in the vendor .data (tx-isp-t23.ko, object tparams
0x28944 bytes); digests recorded from the vendor by
tools/gen_t23_tparams_1225.py (same method as #1204 on T21).
#1226: T31 sensor_fps_control_state fills ctrl +0x30 from
attr->max_integration_time (vendor sensor_fps_control .text 0xcca0:
lhu 180 for +0x2c and +0x30) and sensor_init (.text 0xce0c) does not
write +0x30/+0x34.
--mutate: re-run each check on a mutated copy and require a failure.
"""
import hashlib, re, sys, os

D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver')
T23 = os.path.join(D, 't23', 'tx_isp_t23_core.c')
T31 = os.path.join(D, 't31', 'tx_isp_module.c')
END = 0x13100
MID_SHA = '032b89714eacff2532eaab060646402192be85100d27741950e124d4d22756b9'
PATCH_SHA = '10f4897c765f333e6ad5834fecfe955ec39721456157496cf3acd8e674fc9a21'


def digests(t23):
    m = re.search(r'tparams_prefix_init\[0x13100\] __initconst = \{(.*?)\n\};', t23, re.S)
    if not m:
        return None, None
    b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})\b', m.group(1)))
    if len(b) != END:
        return None, None
    pat = ['%s=%s' % (o, a) for o, a in re.findall(
        r'\(char \*\)tparams \+ (0x[0-9a-f]+)\) = \(const void \*\)\(\(char \*\)\(\(char \*\)&tparams \+ (0x[0-9a-f]+)\)\);', t23)
        if 0x4000 <= int(o, 16) < END]
    return hashlib.sha256(b[0x4000:]).hexdigest(), hashlib.sha256('\n'.join(pat).encode()).hexdigest()


def check_1225(t23):
    m, p = digests(t23)
    return m == MID_SHA and p == PATCH_SHA, (m, p)


def body(src, name):
    i = src.index('\n' + name + '{\n')
    return src[i:src.index('\n}\n', i)]


def check_1226(t31):
    try:
        fps = body(t31, 'static int sensor_fps_control_state(int fps,\n                                    struct tisp_sensor_ctrl_state *ctrl)\n')
        ini = body(t31, 'int sensor_init(struct tisp_sensor_ctrl_state *sensor_ctrl)\n')
    except ValueError:
        return False, 'function not found'
    ok = 'ctrl->max_integration_time_native = attr->max_integration_time;' in fps and \
        'ctrl->integration_time_limit = attr->integration_time_limit;' in fps and \
        'max_integration_time_native' not in fps.replace('ctrl->max_integration_time_native = attr->max_integration_time;', '') and \
        not re.search(r'sensor_ctrl->(max_integration_time_native|integration_time_limit)\s*=', ini)
    return ok, ''


def _last_native(t31):
    k = 'ctrl->max_integration_time_native = attr->max_integration_time;'
    i = t31.rindex(k)          # the sensor_fps_control_state line (sensor_set_mode has the same)
    return t31[:i] + k[:-1] + '_native;' + t31[i + len(k):]


def flip_byte(t23):
    a = t23.index('tparams_prefix_init[0x13100] __initconst = {')
    for k, mm in enumerate(re.finditer(r'0x([0-9a-fA-F]{2})\b', t23[a:])):
        if k == 0x9000 + 1:          # +1: the [0x13100] size token
            p = a + mm.start(1)
            return t23[:p] + '%02x' % (int(mm.group(1), 16) ^ 1) + t23[p + 2:]


def main():
    t23 = open(T23).read(); t31 = open(T31).read()
    if '--print' in sys.argv:
        print(digests(t23)); return 0
    r1, e1 = check_1225(t23); r2, e2 = check_1226(t31)
    print('oracle_fix_1205b: #1225 T23 tparams defaults %s %s; #1226 T31 ctrl +0x30 %s %s' % ('ok' if r1 else 'FAIL', e1 if not r1 else '', 'ok' if r2 else 'FAIL', e2))
    if not (r1 and r2):
        return 1
    if '--mutate' in sys.argv:
        muts = [
            ('1225-byte', lambda: check_1225(flip_byte(t23))[0]),
            ('1225-patch', lambda: check_1225(re.sub(r'(\(char \*\)tparams \+ 0x4[0-9a-f]{3}\) = \(const void \*\)\(\(char \*\)\(\(char \*\)&tparams \+ 0x)([0-9a-f]+)',
                                                     lambda mm: mm.group(1) + '%x' % (int(mm.group(2), 16) + 4), t23, count=1))[0]),
            ('1226-native', lambda: check_1226(_last_native(t31))[0]),
            ('1226-init', lambda: check_1226(t31.replace('    sensor_ctrl->max_integration_time = attr->max_integration_time;\n',
                                                         '    sensor_ctrl->max_integration_time = attr->max_integration_time;\n    sensor_ctrl->integration_time_limit = attr->integration_time_limit;\n', 1))[0]),
        ]
        for n, f in muts:
            if f():
                print('oracle_fix_1205b: mutation %s NOT detected' % n); return 1
        print('oracle_fix_1205b: --mutate ok (%d mutations detected)' % len(muts))
    return 0


if __name__ == '__main__':
    sys.exit(main())
