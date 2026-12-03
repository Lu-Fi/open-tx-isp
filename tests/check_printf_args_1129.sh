#!/bin/sh
# check_printf_args_1129.sh [--mutate] [driver]   (Lu-Fi/openimp #1129, cross-SoC of #1116)
# Source guard: every isp_printf(level, fmt, ...) in the T41 and T30 lifted units and the T31 sources whose format is a literal, an
# LCnn table string or a t41_pf_* / t30_pf_* string passes at least as many arguments as the format has conversions.
# The lift dropped the stack arguments (5th and later) and mapped the per-object stock $LCnn labels to one table, so
# vsnprintf read a garbage %s.  Fixed sites use the stock string and argument list of tx-isp-t41.ko (md5 4bf4e6fb)
# and tx-isp-t30.ko (md5 aa998913).  Allowed short sites (tests/printf_args_1129_allow.txt, "<soc> <function> <format
# prefix>") are only in bodies that are not compiled (#if 0 / REGTRACE tree build) or in stock-own short calls.
# --mutate: dropping the last argument of a fixed site must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver}
allow=$(dirname "$0")/printf_args_1129_allow.txt
scan() { # $1 soc $2 file
	python3 - "$1" "$2" "$allow" <<'PY'
import re,sys
soc,p,al=sys.argv[1:4]
src=open(p).read()
# comments blanked (same length, line numbers stay): the T31 sources quote the decompiler's call in comments
src=re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), src, flags=re.S)
allow=[l.rstrip('\n').split(' ',2) for l in open(al) if l.strip() and not l.startswith('#')]
allow=[(a[1],a[2]) for a in allow if a[0]==soc]
lc={}
for m in re.finditer(r'static const char (LC\d+|t4[01]_pf_\w+|t30_pf_\w+)\[\][^=]*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+);',src):
    lc[m.group(1)]=''.join(re.findall(r'"((?:[^"\\]|\\.)*)"',m.group(2)))
def specs(f): return len(re.findall(r'%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?[diouxXcspn]',f.replace('%%','')))
funcs=[(m.start(),m.group(1)) for m in re.finditer(r'^[a-zA-Z_][\w \*]*?\b(\w+)\([^;{]*\)\s*\n?\{',src,re.M)]
import bisect; starts=[f[0] for f in funcs]
dead=set(); stk=[]
for n,l in enumerate(src.split('\n'),1):
    t=l.strip()
    if t.startswith('#if'): stk.append(t.startswith('#if 0') or bool(stk and stk[-1]))
    elif t.startswith('#else') and stk: stk[-1]=(not stk[-1]) if not (len(stk)>1 and stk[-2]) else True
    elif t.startswith('#endif') and stk: stk.pop()
    if stk and stk[-1]: dead.add(n)
for m in re.finditer(r'\bisp_printf\)?\s*\(',src):
    i=m.end(); d=1; j=i; q=False
    while d and j<len(src):
        c=src[j]
        if q:
            if c=='\\': j+=1
            elif c=='"': q=False
        elif c=='"': q=True
        else: d+= c=='('; d-= c==')'
        j+=1
    parts=[];d=0;cur='';q=False;k=0;call=src[i:j-1]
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
    fm=re.sub(r'^\(uintptr_t\)\s*\((.*)\)$', r'\1', parts[1]).strip(); mm=re.search(r'\b(LC\d+|t4[01]_pf_\w+|t30_pf_\w+)\b',fm)
    if mm and mm.group(1) in lc: f=lc[mm.group(1)]
    elif fm.startswith('"'): f=''.join(re.findall(r'"((?:[^"\\]|\\.)*)"',fm))
    else: continue
    if len(parts)-2>=specs(f): continue
    k=bisect.bisect_right(starts,m.start())-1; fn=funcs[k][1] if k>=0 else '?'
    ln=src.count('\n',0,m.start())+1
    if ln in dead and any(fn==a and f.startswith(b) for a,b in allow): continue
    print('%s line %d %s: %r specs %d args %d' % (soc, src.count('\n',0,m.start())+1, fn, f[:60], specs(f), len(parts)-2))
PY
}
run() { # $1 = driver dir
	out=$(scan t41 "$1/t41/tx_isp_t41_recovered.c"; scan t30 "$1/t30/tx_isp_t30_recovered.c"
	      for f in "$1"/t31/*.c; do scan t31 "$f"; done
	      # T31: stock line numbers, never __LINE__ (tx-isp-t31.ko md5 66be5653)
	      grep -Hn 'isp_printf([^;]*__LINE__' "$1"/t31/*.c | sed 's/^/t31 __LINE__ in isp_printf: /')
	[ -z "$out" ] && return 0
	echo "check_printf_args_1129: isp_printf with fewer arguments than conversions (#1129):"; echo "$out" | head -${CHK_N:-8}; return 1
}
run "$d" || exit 1
echo "check_printf_args_1129: ok (T41 + T30 + T31 isp_printf argument lists, #1129)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/t41" "$tmp/t30" "$tmp/t31"; n=0
for m in 't41:s/isp_printf(2, t41_pf_pi_err, t41_pf_pi_fn, 604, t41_pf_pi_fn, 604, ret);/isp_printf(2, t41_pf_pi_err, t41_pf_pi_fn, 604, t41_pf_pi_fn, 604);/' \
	 't30:s/isp_printf(1, t30_pf_sbus, t30_pf_release, 176);/isp_printf(1, t30_pf_sbus, t30_pf_release);/' \
	 't30:s/, \*(uint32_t \*)((char \*)s8 + 660), (uintptr_t)a3);/, *(uint32_t *)((char *)s8 + 660));/' \
	 't31:s/"tisp_channel_stop", 697, channel_id);/"tisp_channel_stop", 697);/' \
	 't31:s/"tisp_channel_attr_set", 740);/"tisp_channel_attr_set", __LINE__);/'; do
	soc=${m%%:*}; expr=${m#*:}
	cp "$d/t41/tx_isp_t41_recovered.c" "$tmp/t41/"; cp "$d/t30/tx_isp_t30_recovered.c" "$tmp/t30/"; cp "$d"/t31/*.c "$tmp/t31/"
	mf=$tmp/$soc/tx_isp_${soc}_recovered.c; [ $soc = t31 ] && mf=$tmp/t31/tx_isp_core.c
	sed -i "$expr" "$mf"
	cmp -s "$mf" "$d/$soc/${mf##*/}" && { echo "check_printf_args_1129: mutation did not apply: $m"; exit 1; }
	run "$tmp" >/dev/null && { echo "check_printf_args_1129: mutation not caught: $m"; exit 1; }
	n=$((n+1))
done
echo "check_printf_args_1129: --mutate ok ($n mutations caught)"
