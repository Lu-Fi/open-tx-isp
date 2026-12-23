#!/bin/sh
# check_oracle_auto_undecl_1842.sh   (Lu-Fi/openimp#1842)
# oracle_auto.py --headers drops the names gcc reports as undeclared from its keep table.  gcc prints the name in
# typographic quotes under a UTF-8 locale; the old ASCII-quote pattern matched nothing there, so the T40 unit (macros
# VAWB_LD / VAWB_ST listed as functions) never built and the nightly run had no result rows.
# Checks: the pattern of oracle_auto.py finds the name in both quote styles, keep_tree() uses that pattern, and the
# old ASCII-only pattern (mutant) misses the UTF-8 line.
H=$(cd "$(dirname "$0")" && pwd)
python3 - "$H/../tools/ko_emu/oracle_auto.py" <<'PY' || exit 1
import importlib.util, re, sys
src = open(sys.argv[1], encoding='utf-8').read()
spec = importlib.util.spec_from_file_location('oracle_auto', sys.argv[1]); m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
utf = "x.c:139405:10: error: ‘VAWB_ST’ undeclared here (not in a function)\n"
asc = "x.c:139404:10: error: 'VAWB_LD' undeclared here (not in a function)\n"
fn = "x.c:7:3: error: ‘foo_bar’ undeclared (first use in this function)\n"
got = m.UNDECL_RE.findall(utf + asc + fn)
if got != ['VAWB_ST', 'VAWB_LD', 'foo_bar']:
    sys.exit('check_oracle_auto_undecl_1842: FAIL pattern found %r' % (got,))
if 'UNDECL_RE.findall(err)' not in src:
    sys.exit('check_oracle_auto_undecl_1842: FAIL keep_tree() does not use UNDECL_RE')
if re.findall(r"'(\w+)' undeclared", utf):          # mutant: the pattern before #1842
    sys.exit('check_oracle_auto_undecl_1842: FAIL mutant (ASCII-only pattern) matched the UTF-8 line')
print('check_oracle_auto_undecl_1842: ok (both quote styles, mutant misses the UTF-8 line)')
PY
