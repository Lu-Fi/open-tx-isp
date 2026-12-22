#!/bin/sh
# run.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1741)
# With a custom AE library armed (ta_custom_en[0] == 1) the T40 AE state readers report what tisp_ae_algo_handle
# stored in tisp_ae_main_ctrls, as the OEM tx-isp-t40.ko 1.3.1 does (isp_info_show 0x7775c and GetAeExprInfo via
# tisp_g_ae_exprinfo_attr 0x748bc: IT c[3], again c[1], dgain c[2], ISP dgain c[4], total gain c[10], EV c[9] >> 10).
# 1. host run of t40_ae_custom_rep_get (extracted from the driver source): armed -> ctrls values, not armed -> false.
# 2. /proc isp-m0 (t40_isp_status_show) and GetAeExprInfo (regtrace_t40_tuning_copy_ae_expr) take the custom values.
# --mutate: every check must fail on one-line mutations of the source.
set -e
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
HERE=$(cd "$(dirname "$0")" && pwd)
d=${1:-$HERE/../../../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
OUT=$(mktemp -d "${TMPDIR:-/tmp}/t40_1741.XXXXXX")
trap 'rm -rf "$OUT"' EXIT

check() { # $1 = source; 0 = all checks pass
	python3 - "$1" "$OUT" <<'PY' || return 1
import re, subprocess, sys
src = open(sys.argv[1]).read(); out = sys.argv[2]
def body(name):
    m = re.search(r'\n[^\n;]*\b' + name + r'\([^;{]*\)\s*\{', src)
    if not m: return None
    i = m.end(); d = 1
    while d and i < len(src):
        d += src[i] == '{'; d -= src[i] == '}'; i += 1
    return src[m.start():i]
bad = []
st = re.search(r'struct t40_ae_custom_rep \{[^}]*\};', src)
fn = body('t40_ae_custom_rep_get')
if not st or not fn:
    print('FAIL: t40_ae_custom_rep_get missing'); sys.exit(1)
c = r'''#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#define READ_ONCE(x) (x)
static uint32_t tisp_ae_main_ctrls_storage[64];
static int32_t ta_custom_en[2];
''' + st.group(0) + '\n' + fn + r'''
int main(void)
{
    struct t40_ae_custom_rep r = { 0 };
    int i, bad = 0;

    for (i = 0; i < 64; i++) tisp_ae_main_ctrls_storage[i] = 1000u + i;
    tisp_ae_main_ctrls_storage[9] = 5000u << 10;
    ta_custom_en[1] = 1;
    if (t40_ae_custom_rep_get(&r)) { puts("FAIL: reports custom values with ch0 not armed"); bad = 1; }
    ta_custom_en[0] = 2;
    if (t40_ae_custom_rep_get(&r)) { puts("FAIL: reports custom values with slot state 2"); bad = 1; }
    ta_custom_en[0] = 1;
    if (!t40_ae_custom_rep_get(&r)) { puts("FAIL: armed custom AE not reported"); return 1; }
    if (r.it != 1003 || r.again != 1001 || r.dgain != 1002 || r.ispdgain != 1004 || r.total_gain_db != 1010 || r.exposure != 5000) {
        printf("FAIL: it %u again %u dgain %u ispdg %u tg %u ev %u (want 1003 1001 1002 1004 1010 5000)\n",
               r.it, r.again, r.dgain, r.ispdgain, r.total_gain_db, r.exposure);
        bad = 1;
    }
    return bad;
}
'''
open(out + '/h.c', 'w').write(c)
if subprocess.call(['cc', '-O1', '-w', '-o', out + '/h', out + '/h.c']) or subprocess.call([out + '/h']):
    bad.append('host run of t40_ae_custom_rep_get')
want = {
    't40_isp_status_show': ['it = cr.it;', 'again_x1024 = cr.again;', 'dgain = cr.dgain;', 'isp_dgain = cr.ispdgain;',
                            'total_db = cr.total_gain_db;', 'exposure = cr.exposure;'],
    'regtrace_t40_tuning_copy_ae_expr': ['l.it = cr.it;', 'l.again = cr.again;', 'l.dgain = cr.dgain;', 'l.ispdgain = cr.ispdgain;',
                                         'l.total_gain_db = cr.total_gain_db;', 'exposure = cr.exposure;'],
}
rows = [r'"AeIntegrationTime : %u\\n", it\)', r'"AeAGain : %u\\n", again_x1024\)', r'"AeDGain : %u\\n", dgain\)',
        r'"AeIspDGain : %u\\n", isp_dgain\)', r'"TotalGainDb : %u\\n", total_db\)', r'"ExposureValue : %llu\\n", exposure\)']
for name, lines in want.items():
    b = body(name)
    if not b:
        bad.append(name + ' missing'); continue
    m = re.search(r'if \(t40_ae_custom_rep_get\(&cr\)\) \{[^}]*\}', b)
    if not m:
        bad.append(name + ': no custom AE branch'); continue
    for l in lines:
        if l not in m.group(0): bad.append(name + ': missing ' + l)
    tail = b[m.end():]
    if name == 't40_isp_status_show':
        for r in rows:
            if not re.search(r, tail): bad.append(name + ': row after the custom branch: ' + r)
    elif 't40_ae_expr_pack(response, &e, &l)' not in tail or 'l.exposure_value' not in tail:
        bad.append(name + ': custom values not packed')
for x in bad: print('FAIL:', x)
sys.exit(1 if bad else 0)
PY
}

if ! check "$f"; then echo "t40_custom_ae_rep_1741: FAIL"; exit 1; fi
if [ $mut = 1 ]; then
	n=0; k=0
	while IFS='|' read -r from to; do
		n=$((n + 1))
		sed "s/$from/$to/" "$f" >"$OUT/m.c"
		cmp -s "$f" "$OUT/m.c" && { echo "mutant $n not applied: $from"; exit 1; }
		if check "$OUT/m.c" >/dev/null 2>&1; then echo "mutant $n SURVIVED: $from -> $to"; else k=$((k + 1)); fi
	done <<'M'
READ_ONCE(ta_custom_en\[0\]) != 1|READ_ONCE(ta_custom_en[1]) != 1
r->it = READ_ONCE(c\[3\]);|r->it = READ_ONCE(c[13]);
r->again = READ_ONCE(c\[1\]);|r->again = READ_ONCE(c[11]);
r->exposure = READ_ONCE(c\[9\]) >> 10;|r->exposure = READ_ONCE(c[9]);
        again_x1024 = cr.again;|        (void)cr.again;
            l.it = cr.it;|            (void)cr.it;
    seq_printf(m, "AeAGain : %u\\n", again_x1024);|    seq_printf(m, "AeAGain : %u\\n", 1024U);
    seq_printf(m, "AeDGain : %u\\n", dgain);|    seq_printf(m, "AeDGain : %u\\n", 1024U);
M
	echo "t40_custom_ae_rep_1741: mutants killed $k/$n"
	[ $k = $n ] || exit 1
fi
echo "t40_custom_ae_rep_1741: PASS"
