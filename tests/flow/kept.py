#!/usr/bin/env python3
"""kept.py SOC DIR BIN (T10, T20): settings of the application over day, night, a restart and the end of the process.
The stock module keeps its controls in the V4L2 core and applies them again when the next session opens the device; ours has more of them."""
import os, sys, time
from restart import Missing, Stopped
from picture import picture_cam

# Settings of the application against a module without them: set before the first picture they act in every phase, and nothing of them
# is left when they are taken back (openimp #2789).  name, controls to set, controls to take back, registers that show it, phases
PHASES = (('first pictures', 80), ('night', 30), ('day', 30), ('stop', 30), ('kill', 30), ('back', 90))
MANUAL = 'manual_iridix=1 iridix=40 max_iridix=255'
KEPT = (('no setting', (), (), (), PHASES),
        ('anti-fog', ((0x98e903, 1),), ((0x98e903, 0),), (0x803c4,), PHASES),
        ('DPC and DRC ratio', ((0x8000062, 16), (0x80000a2, 200)), ((0x8000062, 128), (0x80000a2, 128)), (0x801cc, 0x801d4, 0x803c4), PHASES),
        ('anti-fog over a strength by hand', ((0x98e903, 1),), ((0x98e903, 0),), (0x803c4,), (('first pictures', 90), ('back', 90))))


def kept(new):
    """-> (setting, phase, registers that differ from the run without settings, strength of the tone mapping, what is wrong or None)"""
    ref = {}; r = []
    for name, put, back, regs, phases in KEPT:
        s = new(); s.start(); hand = name[-4:] == 'hand'
        if hand: s.pictures(1); s.setting(MANUAL)
        for what, n in phases:
            if what in ('night', 'day'): s.night(what == 'night')
            elif what in ('stop', 'kill'): getattr(s, what)(); s.start()
            for c in back if what == 'back' else put if what == 'first pictures' else (): s.val(*c)
            x = s.pictures(n); y = ref.setdefault(what, x); iri = x.get(0x133803c4, 0) & 255; was = 40 if hand else y.get(0x133803c4, 0) & 255; bad = s.k.fault
            d = set() if hand or x is y else {a & 0xfffff for a in {*x, *y} if x.get(a, 0) != y.get(a, 0)}
            if what == 'back': d -= {0x803c4}; bad = bad or d and 'still there' or abs(iri - was) > 10 and 'strength %d, without the setting %d' % (iri, was)          # the strength walks back slowly
            elif put: bad = bad or not hand and d != set(regs) and 'not the registers of the setting' or iri < was + 30 and 'strength %d, without the setting %d' % (iri, was)
            r.append((name, what, sorted(d), iri, bad or None))
    return r


def main():
    soc, d, binf = sys.argv[1:4]; t = time.time(); bad = 0
    for name, what, regs, iri, wrong in kept(lambda: picture_cam(soc)(soc, d, binf, None, ports=False)):
        print('%s: %s, %s: %s, tone mapping %d%s' % (soc, name, what, ' '.join('%#x' % x for x in regs) or 'like without it', iri, wrong and ': RED ' + str(wrong) or ''), flush=True); bad |= bool(wrong)
    print('%s: %.0f s' % (soc, time.time() - t)); return bad


if __name__ == '__main__':
    try: rc = main()
    except (Missing, Stopped) as x: print('%s: RED %s: %s' % (sys.argv[1], 'input missing' if isinstance(x, Missing) else 'stopped', x)); rc = 1
    sys.exit(rc)
