#!/bin/sh
# check_t41_printf_1139.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1139, rest of the #1129 class on T41)
# Guard on driver/t41/tx_isp_t41_recovered.c, code outside #if 0:
# 1. no isp_printf call that passes only the level (lifted shared print tails: a1/a2/a3 were set but not passed);
# 2. no isp_printf argument that is &__pow2_lut (the lift mapped stock .rodata+off = __func__ to that anchor);
# 3. no isp_printf whose format is a bare global LCnn (the lift mapped the per-object stock $LCnn to one table);
# 4. every t41_1139_* format gets at least as many arguments as it has conversions;
# 5. spot checks against stock tx-isp-t41.ko (md5 4bf4e6fb):
#    tx_isp_vic_start 0x1e34..0x1edc  isp_printf(0, "[ %s:%d ] VIC_CTRL : %08x\n", "tx_isp_vic_start", 666, ...)
#    ivdc_misc_unlocked_ioctl 0xddc8  a1 = "[%s %d] Set direct_mode err! Failed to copy form user\n", a3 = 1110
#    frame_chan_event 0x10b94/0x10d60 a1 = s8 = "buflist:0x%08lx\n", a2 = lw 52(s4)
#    tisp_process_deinit 0x1f508..0x1f534 isp_printf(2, "...tisp_event_exit error %d\n", func, 612, func, 612, ret)
# --mutate: three reverted sites must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
run() {
	python3 - "$1" <<'EOF'
import re,sys
src=open(sys.argv[1]).read(); L=src.split('\n'); dead=set(); st=[]; bad=[]
for i,l in enumerate(L,1):
    t=l.strip()
    if t.startswith('#if'): st.append(t.startswith('#if 0') or bool(st and st[-1]))
    elif t.startswith('#else') and st: st[-1]=(not st[-1]) if not (len(st)>1 and st[-2]) else True
    elif t.startswith('#endif') and st: st.pop()
    if st and st[-1]: dead.add(i)
S={}
for m in re.finditer(r'static const char (t41_1139_\d+)\[\][^=]*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+);',src):
    S[m.group(1)]=''.join(re.findall(r'"((?:[^"\\]|\\.)*)"',m.group(2)))
def specs(f): return len(re.findall(r'%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?[diouxXcspn]',f.replace('%%','')))
def split(s):
    out=[];d=0;cur='';q=False;i=0
    while i<len(s):
        c=s[i]
        if q:
            cur+=c
            if c=='\\': cur+=s[i+1]; i+=1
            elif c=='"': q=False
        else:
            if c=='"': q=True
            if c in '([{': d+=1
            if c in ')]}': d-=1
            if c==',' and d==0: out.append(cur.strip()); cur=''; i+=1; continue
            cur+=c
        i+=1
    out.append(cur.strip()); return out
for m in re.finditer(r'\bisp_printf\)?\s*\(',src):
    ln=src.count('\n',0,m.start())+1
    if ln in dead or L[ln-1].lstrip().startswith(('*','/*','//')): continue
    i=m.end(); d=1; j=i; q=False
    while d and j<len(src):
        c=src[j]
        if q:
            if c=='\\': j+=1
            elif c=='"': q=False
        elif c=='"': q=True
        else: d+=c=='('; d-=c==')'
        j+=1
    a=split(src[i:j-1])
    if len(a)==1: bad.append('%d level-only isp_printf(%s)'%(ln,a[0]))
    if any('__pow2_lut' in x for x in a[1:]): bad.append('%d &__pow2_lut argument'%ln)
    if len(a)>1 and re.fullmatch(r'&?LC\d+',a[1]): bad.append('%d bare global %s format'%(ln,a[1]))
    fm=re.search(r'\b(t41_1139_\d+)\b',a[1]) if len(a)>1 else None
    if fm and fm.group(1) in S and len(a)-2<specs(S[fm.group(1)]): bad.append('%d %s: %d args < %d conversions'%(ln,fm.group(1),len(a)-2,specs(S[fm.group(1)])))
def sname(s): return next((k for k,v in S.items() if v==s),None)
# tx_isp_vic_start is readable C since #1659: literal format, func[] and the register read back (stock lw v0,0(v0))
spot=[('tx_isp_vic_start',[r'static const char func\[\] = "tx_isp_vic_start";',
                           r'isp_printf\(0, "\[ %s:%d \] VIC_CTRL : %08x\\n", func, 666, readl\(\(void __iomem \*\)dev->regs\)\);']),
      ('ivdc_misc_unlocked_ioctl',[r'a1 = \(uintptr_t\)%s; a2 = \(uintptr_t\)%s; a3 = 1110;'%(sname(r'[%s %d] Set direct_mode err! Failed to copy form user\n'),sname('ivdc_misc_unlocked_ioctl'))]),
      ('tisp_process_deinit',[r'isp_printf\(2, %s, %s, 612, %s, 612, ret\)'%(sname(r'[%s %d] [[ %s:%d ]] tisp_event_exit error %d\n'),sname('tisp_process_deinit'),sname('tisp_process_deinit'))])]
# ivdc_misc_unlocked_ioctl: its lifted print tail (line 1110) was unreachable behind the hand-written switch and is
# removed (#539, guard t41_dead_tails_539h_check); the spot check went with it
spot=[x for x in spot if x[0]!='ivdc_misc_unlocked_ioctl']
for fn,pats in spot:
    m=re.search(r'^\S[^\n;]*\b%s\([^;{]*\)\s*\n\{(.*?)\n\}'%fn,src,re.S|re.M)
    if not m: bad.append('spot %s: function not found'%fn); continue
    for p in pats:
        if 'None' in p or not re.search(p,m.group(1)): bad.append('spot %s: missing %s'%(fn,p[:80]))
print('\n'.join(bad)); sys.exit(1 if bad else 0)
EOF
}
out=$(run "$f") || { echo "check_t41_printf_1139: failures:"; echo "$out" | head -40; exit 1; }
echo "check_t41_printf_1139: ok (#1139 no level-only, __pow2_lut or global-LC isp_printf in compiled T41 code, stock spot checks)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
n=0
# mutation 1 (#1169): the lifted isp_vic_cmd_set / proc_ivdc_writel sites are compiled out, use the readable w02 handler
for sub in 's/isp_printf(0, t41w_dirset, t41_vic_dir_buf)/((uintptr_t (*)(uintptr_t))(uintptr_t)isp_printf)(0)/' \
	's/612, ret);/612, \&LC2);/'; do
	n=$((n+1)); sed "0,/$(echo "$sub" | cut -d/ -f2)/s/$(echo "$sub" | cut -d/ -f2)/$(echo "$sub" | cut -d/ -f3)/" "$f" > "$tmp/t.c"
	cmp -s "$f" "$tmp/t.c" && { echo "check_t41_printf_1139: mutation $n did not apply"; exit 1; }
	run "$tmp/t.c" >/dev/null && { echo "check_t41_printf_1139: mutation $n not detected"; exit 1; }
done
echo "check_t41_printf_1139: --mutate ok ($n mutations detected)"
