#!/bin/sh
# check_t21_t23_printf_args.sh [--mutate] [repo root]   (Lu-Fi/openimp #1129)
# Source guard for the lifted isp_printf sites of driver/t23/tx_isp_t23_core.c and driver/t21/tx_isp_t21_recovered.c
# (fixed against the stock tx-isp-t23.ko md5 5f3ea370 / tx-isp-t21.ko md5 61a560d5):
# 1. every isp_printf(level, fmt, ...) with a literal, LCnn or t2x_pf_N format passes at least as many arguments as
#    the format has conversions (the lift dropped the 5th+ stack arguments).  Only OEM-own short sites with an int
#    conversion are allowed: printf_func0 "AE0 Current IntNum %d" (OEM 0x44460 passes nothing).
# 2. (also for the cast-call form with (uintptr_t)("...") formats) no %s argument is a lost .rodata relocation ("0 + 736", "a2 + 2608", a bare number or &__param_str_*): those
#    printed a garbage pointer; the fix passes the OEM function-name string.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
root=${1:-$(dirname "$0")/..}
f23=$root/driver/t23/tx_isp_t23_core.c; f21=$root/driver/t21/tx_isp_t21_recovered.c
[ -f "$f23" ] && [ -f "$f21" ] || { echo "usage: $0 [--mutate] [repo root]" >&2; exit 2; }

run() { # $1 = source file; prints failures, returns 1 on any
	python3 - "$1" <<'EOF'
import re,sys
src=open(sys.argv[1]).read()
lc={}
for m in re.finditer(r'static const char (LC\d+|t2[13]_pf_\d+)\[\][^=]*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+);',src):
    lc[m.group(1)]=''.join(re.findall(r'"((?:[^"\\]|\\.)*)"',m.group(2)))
def convs(f): return re.findall(r'%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?([diouxXcspn])',f.replace('%%',''))
BAD=re.compile(r'^(?:\(uintptr_t\)\()?(?:(?:\w+ \+ )?\d+|&?__param_str_\w+)\)?$')
OEM_SHORT=('AE0 Current IntNum %d',)
# Unreferenced lifted statics (not compiled into the module; nm shows no symbol): their short sites miss only int
# arguments (%d/%ld); %s/%p arguments are still checked.  Remove a name once the function is wired or rewritten.
DEAD_INT_ONLY=set()   # the last names were removed as dead code (openimp #539, removed_dead_1222.tsv)
import bisect
funcs=[(m.start(),m.group(1)) for m in re.finditer(r'^[a-zA-Z_][\w \*]*?\b(\w+)\([^;{]*\)\s*(?:\n)?\{',src,re.M)]
starts=[x[0] for x in funcs]
bad=0
for m in re.finditer(r'isp_printf\)?\s*\(',src):
    i=m.end(); d=1; j=i; q=False
    while d and j<len(src):
        c=src[j]
        if q:
            if c=='\\': j+=1
            elif c=='"': q=False
        elif c=='"': q=True
        else: d+= c=='('; d-= c==')'
        j+=1
    call=src[i:j-1]; parts=[]; d=0; cur=''; q=False; k=0
    while k<len(call):
        c=call[k]
        if q:
            cur+=c
            if c=='\\': cur+=call[k+1]; k+=1
            elif c=='"': q=False
        else:
            if c=='"': q=True
            if c in '([': d+=1
            if c in ')]': d-=1
            if c==',' and d==0: parts.append(cur.strip()); cur=''; k+=1; continue
            cur+=c
        k+=1
    parts.append(cur.strip())
    if len(parts)<2: continue
    fm=parts[1]; mm=re.search(r'\b(LC\d+|t2[13]_pf_\d+)\b',fm)
    if mm and mm.group(1) in lc: f=lc[mm.group(1)]
    elif re.fullmatch(r'[\s()]*(?:\((?:uintptr_t|const char \*|char \*)\)[\s(]*)*("(?:[^"\\]|\\.)*"\s*)+\)*',fm): f=''.join(re.findall(r'"((?:[^"\\]|\\.)*)"',fm))
    else: continue
    cv=convs(f); args=parts[2:]; ln=src.count('\n',0,m.start())+1
    k=bisect.bisect_right(starts,m.start())-1; fn=funcs[k][1] if k>=0 else '?'
    dead_ok = fn in DEAD_INT_ONLY and all(c not in 'sp' for c in cv[len(args):])
    if len(args)<len(cv) and not f.startswith(OEM_SHORT) and not dead_ok:
        print('line %d: %r specs %d args %d' % (ln,f[:60],len(cv),len(args))); bad=1
    for n,c in enumerate(cv):
        if c=='s' and n<len(args) and BAD.match(args[n]):
            print('line %d: %%s gets %r (lost .rodata relocation)' % (ln,args[n])); bad=1
sys.exit(bad)
EOF
}
bad=0
for f in "$f23" "$f21"; do
	out=$(run "$f") || { echo "check_t21_t23_printf_args: #1129 $f:"; echo "$out" | head -30; bad=1; }
done
[ $bad = 0 ] || exit 1
echo "check_t21_t23_printf_args: ok (#1129 isp_printf argument lists, %s strings)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
n=0
for fm in "$f23|s/, 344, ctx); }/, 344); }/" \
	  "$f23|s/isp_printf(0, \(t23_pf_[0-9]*\), t23_pf_[0-9]*, 1096, /isp_printf(0, \1, 6572, 1096, /" \
	  "$f21|s/, 670, param_id);/, 670);/" \
	  "$f23|s/\"isp_core_tunning_release\", 3111);/\"isp_core_tunning_release\");/" \
	  "$f21|s/(uintptr_t)(219), (uintptr_t)(fmt));/(uintptr_t)(fmt));/" \
	  "$f23|s/(uintptr_t)(\"ispcore_video_s_stream\"), (uintptr_t)(1320));/(uintptr_t)(\"ispcore_video_s_stream\"));/;s/\"ispcore_video_s_stream\", 1320);/\"ispcore_video_s_stream\");/"; do
	n=$((n + 1)); src=${fm%%|*}; m=${fm#*|}
	sed "$m" "$src" > "$tmp/m.c"
	cmp -s "$src" "$tmp/m.c" && { echo "check_t21_t23_printf_args: mutation $n did not apply"; exit 1; }
	run "$tmp/m.c" >/dev/null && { echo "check_t21_t23_printf_args: mutation $n not detected"; exit 1; }
done
echo "check_t21_t23_printf_args: $n mutations detected"
