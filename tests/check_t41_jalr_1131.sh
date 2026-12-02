#!/bin/sh
# check_t41_jalr_1131.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1131, T41 part)
# The lifter resolved unresolved jalr targets to address 0 of the stock .text = isp_printf.  Guard on
# driver/t41/tx_isp_t41_recovered.c (code outside #if 0):
# 1. every isp_printf call passes a level constant 0..7 first (no pointer/register "level", no kmalloc size);
# 2. spot checks against stock tx-isp-t41.ko (md5 61eb2efa):
#    tisp_suspend_all 0x1f564..0x1f5b4  isp_printf(0, "Enter the suspend", "tisp_suspend_all", 659)
#    tisp_suspend_all 0x1f758..0x1f778  isp_printf(2, "...(size: %d %d)", "tisp_suspend_all", 697, v0, v1)
#    tisp_resume_all  0x1f788..0x1f7dc  isp_printf(0, "Enter the resume", "tisp_resume_all", 713)
#    tisp_resume_all  0x1f8f4..0x1f914  isp_printf(2, "[%s %d] [%s %d]", "tisp_resume_all", 738, ...)
#    frame_channel_unlocked_ioctl 0x11700  jalr s4 = private_kmalloc(12, s7 | 0xc0)
# --mutate: three reverted sites must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
run() {
	python3 - "$1" <<'EOF'
import re,sys,bisect
src=open(sys.argv[1]).read(); L=src.split('\n'); dead=set(); st=[]; bad=0
for i,l in enumerate(L,1):
    t=l.strip()
    if t.startswith('#if'): st.append(t.startswith('#if 0') or (st and st[-1]))
    elif t.startswith('#else') and st: st[-1]=(not st[-1]) if not (len(st)>1 and st[-2]) else True
    elif t.startswith('#endif') and st: st.pop()
    if st and st[-1]: dead.add(i)
funcs=[(m.start(),m.group(1)) for m in re.finditer(r'^[a-zA-Z_][\w \*]*?\b(\w+)\([^;{]*\)\s*\n\{',src,re.M)]
starts=[x[0] for x in funcs]
for m in re.finditer(r'isp_printf\)?\s*\(',src):
    ln=src.count('\n',0,m.start())+1
    if ln in dead: continue
    line=L[ln-1]
    if line.lstrip().startswith(('*','/*','//')) or re.search(r'\bisp_printf\s*\(\s*uint32_t level',line) or re.match(r'\s*(static\s+)?int32_t isp_printf\(',line): continue
    i=m.end(); dd=1; j=i; first=None
    while dd and j<len(src):
        c=src[j]
        if c=='(': dd+=1
        elif c==')': dd-=1
        if dd==1 and c==',' and first is None: first=src[i:j]
        j+=1
    a=(first if first is not None else src[i:j-1]).strip()
    if re.fullmatch(r'(\(uintptr_t\)\s*)?\(?\s*[0-7]\s*\)?',a): continue
    k=bisect.bisect_right(starts,m.start())-1; fn=funcs[k][1] if k>=0 else '?'
    if fn=='isp_printf': continue
    print('tx_isp_t41_recovered.c:%d: isp_printf(%s, ...) in %s (unresolved jalr?)' % (ln,a[:30],fn)); bad=1
for need,msg in (('isp_printf(0, t41_pf_42, t41_pf_209, 659)','tisp_suspend_all entry print (stock 0x1f564)'),
                 ('isp_printf(2, t41_pf_211, t41_pf_209, 697,','tisp_suspend_all size print (stock 0x1f758)'),
                 ('isp_printf(0, t41_pf_213, t41_pf_210, 713)','tisp_resume_all entry print (stock 0x1f788)'),
                 ('isp_printf(2, t41_pf_212, t41_pf_210, 738, t41_pf_210, 738)','tisp_resume_all print (stock 0x1f8f4)'),
                 ('private_kmalloc(12, (gfp_t)(s7 | 192))','frame_channel_unlocked_ioctl kmalloc (stock 0x11700)')):
    if need not in src: print('missing #1131 stock call: '+msg); bad=1
for name,val in (('t41_pf_209','tisp_suspend_all'),('t41_pf_210','tisp_resume_all'),('t41_pf_213','[%s %d] Enter the resume ... \\n')):
    if not re.search(r'static const char %s\[\][^=]*= "%s";' % (name,re.escape(val)),src): print('string %s != stock "%s"' % (name,val)); bad=1
sys.exit(bad)
EOF
}
out=$(run "$f") || { echo "check_t41_jalr_1131: failures:"; echo "$out" | head -40; exit 1; }
echo "check_t41_jalr_1131: ok (#1131 no unresolved-jalr isp_printf in compiled T41 code, stock spot checks)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for m in 's/isp_printf(0, t41_pf_42, t41_pf_209, 659)/isp_printf(0)/' \
	 's/(uintptr_t)private_kmalloc(12, (gfp_t)(s7 | 192))/((uintptr_t (*)(uintptr_t, uintptr_t))(uintptr_t)isp_printf)(12, s7 | 192)/' \
	 's/isp_printf(2, t41_pf_212, t41_pf_210, 738, t41_pf_210, 738)/((uintptr_t (*)(uintptr_t))(uintptr_t)isp_printf)(s3)/'; do
	n=$((n + 1)); sed "$m" "$f" > "$tmp/t.c"
	cmp -s "$f" "$tmp/t.c" && { echo "check_t41_jalr_1131: mutation $n did not apply"; exit 1; }
	run "$tmp/t.c" >/dev/null && { echo "check_t41_jalr_1131: mutation $n not detected"; exit 1; }
done
echo "check_t41_jalr_1131: $n mutations detected"
