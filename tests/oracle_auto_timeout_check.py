#!/usr/bin/env python3
"""oracle_auto build timeout guard (openimp #539, 2026-12-22): the unit build timeout must grow with the host load
(a T23 core build took > 900 s at load > 70 and every function became UNGEN) and honour ORACLE_BUILD_TIMEOUT.
--mutate: a fixed 900 s timeout must fail the check."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
import oracle_auto as oa


def check(fn):
    os.environ.pop('ORACLE_BUILD_TIMEOUT', None)
    cpus = os.cpu_count() or 1
    real = os.getloadavg
    try:
        os.getloadavg = lambda: (0.1, 0.1, 0.1)
        if fn() != 900: return 'idle host: %d != 900' % fn()
        os.getloadavg = lambda: (cpus * 4.0, 0, 0)
        if fn() <= 900: return 'load %.0f: timeout %d not raised' % (cpus * 4.0, fn())
        os.getloadavg = lambda: (cpus * 100.0, 0, 0)
        if fn() > 3600: return 'cap 3600 exceeded: %d' % fn()
        os.environ['ORACLE_BUILD_TIMEOUT'] = '1234'
        if fn() != 1234: return 'ORACLE_BUILD_TIMEOUT ignored'
    finally:
        os.getloadavg = real
        os.environ.pop('ORACLE_BUILD_TIMEOUT', None)
    src = open(oa.__file__).read()
    if src.count("sh(['bash', a.check_soc, a.soc], env, timeout=build_timeout())") != 3:
        return 'not every unit build uses build_timeout()'
    return None


err = check(oa.build_timeout)
if err:
    print('oracle_auto_timeout_check: FAIL ' + err); sys.exit(1)
if '--mutate' in sys.argv and check(lambda base=900, cap=3600: 900) is None:
    print('oracle_auto_timeout_check: mutant fixed-900 survived'); sys.exit(1)
print('oracle_auto_timeout_check: ok')
