#!/bin/sh
# check_makefile_lists_1555.sh [--mutate] [Makefile]   (Lu-Fi/openimp #1555)
# Guards the test lists of tests/Makefile against merge artefacts:
#  - ORACLES / CHECK_TARGETS / TESTS / TARGET_TESTS: exactly one ":=" and it comes before every "+="
#    (a later ":=" silently dropped all T40 oracles from check-oracles, #1555)
#  - ORACLES: no duplicates, every entry is a target
#  - every oracle target (*_oracle, *_binoracle_*, *_selforacle_*) is in ORACLES or in
#    oracles_outside_check.txt (with a reason)
#  - no recipe line runs two "sh ./x.sh" without a separator (the second script was only an
#    argument of the first, check_t23_isp_fs.sh never ran, #1555)
# --mutate: re-runs the checks on broken copies; every mutant must fail.
set -u
here=$(cd "$(dirname "$0")" && pwd)
mut=0; [ "${1:-}" = "--mutate" ] && { mut=1; shift; }
mk=${1:-$here/Makefile}
allow=$here/oracles_outside_check.txt

check() { # $1 Makefile
	python3 - "$1" "$allow" <<'PYEOF'
import re, subprocess, sys, os
mk, allow = sys.argv[1], sys.argv[2]
src = open(mk).read().split('\n')
bad = []
for v in ('ORACLES', 'CHECK_TARGETS', 'TESTS', 'TARGET_TESTS'):
    ass = [(i + 1, m.group(1)) for i, l in enumerate(src)
           for m in [re.match(r'^%s\s*([:?+]?=)' % v, l)] if m]
    sets = [a for a in ass if a[1] != '+=']
    if len(sets) != 1 or sets[0][1] != ':=' or sets[0][0] != ass[0][0]:
        bad.append('%s: need exactly one leading ":=", got %s' % (v, ass[:1] + sets))
# evaluated ORACLES value
out = subprocess.run(['make', '-s', '--no-print-directory', '-C', os.path.dirname(os.path.abspath(mk)),
                      '-f', os.path.basename(mk), '-f', '-', 'print-oracles-1555'],
                     input='print-oracles-1555:\n\t@echo $(ORACLES)\n', capture_output=True, text=True)
ors = out.stdout.split()
if out.returncode or not ors:
    bad.append('cannot evaluate ORACLES: ' + out.stderr.strip()[:200])
dup = sorted({x for x in ors if ors.count(x) > 1})
if dup:
    bad.append('ORACLES duplicates: ' + ' '.join(dup))
targets = {m.group(1) for l in src for m in [re.match(r'^([A-Za-z0-9_]+):(?!=)', l)] if m}
miss = [x for x in ors if x not in targets]
if miss:
    bad.append('ORACLES entries without target: ' + ' '.join(miss))
al = {}
for l in open(allow):
    l = l.split('#', 1)[0].strip()
    if l:
        al[l] = 1
orc = sorted(t for t in targets if re.search(r'_oracle$|_binoracle_|_selforacle_', t))
nl = [t for t in orc if t not in ors and t not in al]
if nl:
    bad.append('oracle targets neither in ORACLES nor in oracles_outside_check.txt: ' + ' '.join(nl))
stale = [t for t in al if t not in targets or t in ors]
if stale:
    bad.append('stale oracles_outside_check.txt entries: ' + ' '.join(stale))
for i, l in enumerate(src):
    if l.startswith('\t') and len(re.findall(r'(?:^|\s)(?:sh\s+)?\./[A-Za-z0-9_/.-]+\.sh\b', l)) > 1 \
            and not re.search(r'&&|\|\||;', l):
        bad.append('line %d runs two scripts without a separator: %s' % (i + 1, l.strip()[:100]))
if bad:
    print('\n'.join('FAIL ' + b for b in bad))
    sys.exit(1)
print('ok: %d oracles in ORACLES, %d listed outside, lists cumulative' % (len(ors), len(al)))
PYEOF
}

if [ $mut = 0 ]; then
	out=$(check "$mk") && { echo "check_makefile_lists_1555: $out"; exit 0; }
	echo "$out"; exit 1
fi
check "$mk" >/dev/null || { echo "check_makefile_lists_1555: base copy is red"; exit 1; }
d=$(mktemp -d "${TMPDIR:-/tmp}/mk1555.XXXXXX"); trap 'rm -rf "$d"' EXIT
n=0; dead=0
mutant() { # $1 name, $2 sed/awk program applied to the Makefile copy
	n=$((n + 1)); m=$d/Makefile; cp "$mk" "$m"; cp "$here"/*.sh "$d"/ 2>/dev/null
	eval "$2" || { echo "mutant $1: could not apply"; return; }
	cmp -s "$mk" "$m" && { echo "mutant $1: no change"; return; }
	if check "$m" >/dev/null 2>&1; then echo "mutant $1: SURVIVED"; else dead=$((dead + 1)); fi
}
mutant reset_oracles 'sed -i "/^check-oracles:/i ORACLES := t23_vfp_oracle" "$m"'
mutant oracles_eq 'sed -i "0,/^ORACLES :=/s//ORACLES =/" "$m"'
mutant dup_oracle 'sed -i "0,/^ORACLES +=/s/\$/ t40_g_ctrl_oracle/" "$m"'
mutant drop_t40 'sed -i "s/ t40_tccm_1419_oracle//" "$m"'
mutant ghost_entry 'sed -i "0,/^ORACLES +=/s/\$/ t40_no_such_oracle/" "$m"'
mutant new_oracle 'printf "\nt40_new_1555_oracle:\n\tsh ./x.sh\n" >> "$m"'
mutant joined_line 'sed -i "s#^\tsh ./check_t40_t30_jalr.sh --mutate ..\$#& ./check_t23_isp_fs.sh ../driver/t23#" "$m"'
mutant reset_checktargets 'printf "\nCHECK_TARGETS := x\n" >> "$m"'
echo "check_makefile_lists_1555: mutants $dead of $n killed"
[ $dead = $n ]
