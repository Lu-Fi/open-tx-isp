#!/bin/sh
# check_t41_vae_direct_1480.sh [--mutate] [repo root]   (Lu-Fi/openimp #1480)
# The translated T41 vendor AE (tx_isp_t41_vae_gen.inc, t41_vendor_ae=1) and defog (tx_isp_t41_dfg_gen.inc, t41_defog=1)
# run every frame.  Their per-frame functions must use the direct accessors vd_* (one load/store like the OEM
# instruction) and not the noinline guards vae_lw/lh/lhu/lb/lbu/sw/sh/sb (~15 instructions per access: 2.1-3.1x vendor
# instructions per frame before #1480).  Checked here:
#  1. every function reachable from the per-frame roots (tisp_ae_calc_process, tisp_ae_algo_handle, the sensor_*
#     callbacks; tisp_defog_process / _interrupt_static / _ev_update) and the five hot functions named in #1480 are
#     listed in tools/t41_vae/direct_ae.txt / direct_dfg.txt, and no listed body contains a guarded access;
#  2. the vd_* macros are plain dereferences; the generators run directpath.py;
#  3. with T41_OBJ (driver/t41/tx_isp_t41_recovered.o of this tree, mipsel) and OBJDUMP: no listed function calls a
#     guard helper in the object;
#  4. with T41_OEM_KO + T41_UC_PY (+ T41_OBJ, T41_AE_TUNE_DUMPS): tools/ko_emu/oracle_t41_vae_direct_1480.py (stock
#     tisp_ae_tune bit-exact on the recorded camera steps, at most 1.3 x the vendor's instructions per step).
# --mutate: a guarded access back in a hot body, a hot function dropped from the list, or a guard call inside vd_lw
# must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
R=${1:-$(dirname "$0")/..}
D=$R/driver/t41; T=$R/tools/t41_vae
for f in $D/tx_isp_t41_vae_gen.inc $D/tx_isp_t41_dfg_gen.inc $D/tx_isp_t41_vae.h $T/direct_ae.txt $T/direct_dfg.txt $T/directpath.py; do
	[ -f "$f" ] || { echo "check_t41_vae_direct_1480: missing $f" >&2; exit 2; }
done
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
run() {  # $1 vae_gen.inc $2 dfg_gen.inc $3 vae.h $4 direct_ae.txt $5 direct_dfg.txt
	python3 -I - "$@" <<'PY' || return 1
import re, sys
vae, dfg, hdr, lae, ldf = sys.argv[1:6]
GUARD = re.compile(r'\bvae_(lw|lhu|lh|lbu|lb|sw|sh|sb)\(')
SENS = ['sensor_alloc_analog_gain', 'sensor_alloc_analog_gain_short', 'sensor_alloc_digital_gain', 'sensor_alloc_integration_time',
        'sensor_alloc_integration_time_short', 'sensor_end_changes', 'sensor_set_analog_gain', 'sensor_set_analog_gain_short',
        'sensor_set_digital_gain', 'sensor_set_integration_time', 'sensor_set_integration_time_short', 'sensor_start_changes']
HOT = {'vae': ['tisp_ae_algo_handle', 'tisp_ae_tune', 'tisp_ae_weight_mean'],
       'dfg': ['Tiziano_defog_soft', 'tisp_defog_write_reg_para1', 'tisp_defog_write_reg_para2']}
bad = []
for tag, inc, lst, roots in (('vae', vae, lae, ['tisp_ae_calc_process', 'tisp_ae_algo_handle'] + SENS),
                             ('dfg', dfg, ldf, ['tisp_defog_process', 'tisp_defog_interrupt_static', 'tisp_defog_ev_update'])):
    src = open(inc).read()
    bodies = {m.group(1): m.group(2) for m in re.finditer(r'^u64 noinline vae_(\w+)\(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp\)\n\{\n(.*?)\n\}\n', src, re.S | re.M)}
    listed = {l.strip() for l in open(lst) if l.strip() and not l.startswith('#')}
    for r in roots:
        if r not in bodies: bad.append('%s: root %s not found' % (tag, r))
    g = {n: {x for x in re.findall(r'\bvae_(\w+)', b) if x in bodies and x != n} for n, b in bodies.items()}
    seen, st = set(), [r for r in roots if r in bodies]
    while st:
        n = st.pop()
        if n not in seen: seen.add(n); st += g[n]
    for n in sorted((seen | set(HOT[tag])) - listed): bad.append('%s: per-frame function %s not in %s' % (tag, n, lst))
    for n in sorted(listed):
        if n not in bodies: bad.append('%s: listed %s not found' % (tag, n)); continue
        k = len(GUARD.findall(bodies[n]))
        if k: bad.append('%s: %s has %d guarded accesses' % (tag, n, k))
    if not listed or not seen: bad.append('%s: empty list or call tree' % tag)
h = open(hdr).read()
for m in ('lw', 'lhu', 'lbu', 'lh', 'lb', 'sw', 'sh', 'sb'):
    d = re.search(r'^#define vd_%s\(a, (?:v, )?pc\)\s+(.*)$' % m, h, re.M)
    if not d: bad.append('vae.h: vd_%s missing' % m); continue
    body = re.sub(r'/\*.*?\*/', '', d.group(1)).strip()
    if 'vae_' in body or '(a, pc)' in body or not re.fullmatch(r'[()\w *=,+-]+', body) or body.count('*') < 1:
        bad.append('vae.h: vd_%s is not a plain access: %s' % (m, body))
if bad:
    print('check_t41_vae_direct_1480: ' + '; '.join(bad[:8])); sys.exit(1)
PY
	return 0
}
run $D/tx_isp_t41_vae_gen.inc $D/tx_isp_t41_dfg_gen.inc $D/tx_isp_t41_vae.h $T/direct_ae.txt $T/direct_dfg.txt || exit 1
grep -q 'directpath.py.*direct_ae.txt' $T/gen.sh && grep -q 'directpath.py.*direct_dfg.txt' $T/gen_defog.sh ||
	{ echo "check_t41_vae_direct_1480: gen.sh / gen_defog.sh do not run directpath.py"; exit 1; }
cp $D/tx_isp_t41_vae_gen.inc $W/idem.inc
python3 -I $T/directpath.py $W/idem.inc $(grep -v '^#' $T/direct_ae.txt) && cmp -s $W/idem.inc $D/tx_isp_t41_vae_gen.inc ||
	{ echo "check_t41_vae_direct_1480: directpath.py is not idempotent on the committed vae_gen.inc"; exit 1; }
if [ -n "$T41_OBJ" ]; then
	OD=${OBJDUMP:-mipsel-linux-objdump}
	n=$($OD -dr --no-show-raw-insn "$T41_OBJ" | python3 -I -c '
import re, sys
want = {"vae_" + l.strip() for f in sys.argv[1:] for l in open(f) if l.strip() and not l.startswith("#")}
cur = None; hits = []
for l in sys.stdin:
    m = re.match(r"^[0-9a-f]+ <([^>]+)>:$", l)
    if m: cur = m.group(1).split(".")[0]; continue
    if cur in want and re.search(r"R_MIPS_\w+\s+(\.text\.)?vae_(lw|lhu|lbu|sw|sh|sb)(\.constprop\.\d+)?$", l.strip()): hits.append(cur)
print(len(hits), " ".join(sorted(set(hits))[:6]))' $T/direct_ae.txt $T/direct_dfg.txt)
	[ "${n%% *}" = 0 ] || { echo "check_t41_vae_direct_1480: guard calls in listed functions of $T41_OBJ: $n"; exit 1; }
	if [ -n "$T41_OEM_KO" ] && [ -n "$T41_UC_PY" ] && [ -n "$T41_AE_TUNE_DUMPS" ]; then
		"$T41_UC_PY" $R/tools/ko_emu/oracle_t41_vae_direct_1480.py "$T41_OEM_KO" "$T41_OBJ" --dumps $T41_AE_TUNE_DUMPS --ratio 1.3 || exit 1
	fi
fi
echo "check_t41_vae_direct_1480: ok (per-frame vendor AE / defog translation uses direct accesses)"
[ $mut = 1 ] || exit 0
n=0
for m in "a:/^u64 noinline vae_tisp_ae_weight_mean(/,/^}/s/vd_lw(/vae_lw(/" \
	 "d:/^u64 noinline vae_Tiziano_defog_soft(/,/^}/s/vd_lw(/vae_lw(/" \
	 "l:/^tisp_ae_tune\$/d" \
	 "L:/^tisp_defog_write_reg_para2\$/d" \
	 "h:s/^#define vd_lw(a, pc)  .*/#define vd_lw(a, pc)  vae_lw(a, pc)/"; do
	w=${m%%:*}; e=${m#*:}
	cp $D/tx_isp_t41_vae_gen.inc $W/v.inc; cp $D/tx_isp_t41_dfg_gen.inc $W/d.inc; cp $D/tx_isp_t41_vae.h $W/v.h
	cp $T/direct_ae.txt $W/la.txt; cp $T/direct_dfg.txt $W/ld.txt
	case $w in a) f=$W/v.inc;; d) f=$W/d.inc;; l) f=$W/la.txt;; L) f=$W/ld.txt;; h) f=$W/v.h;; esac
	cp $f $W/orig; sed -i "$e" $f
	cmp -s $f $W/orig && { echo "check_t41_vae_direct_1480: mutation did not apply: $m"; exit 1; }
	run $W/v.inc $W/d.inc $W/v.h $W/la.txt $W/ld.txt >/dev/null 2>&1 && { echo "check_t41_vae_direct_1480: mutation not caught: $m"; exit 1; }
	n=$((n + 1))
done
echo "check_t41_vae_direct_1480: $n mutations caught"
