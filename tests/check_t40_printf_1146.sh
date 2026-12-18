#!/bin/sh
# check_t40_printf_1146.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1146, T40 member of the #1139 class)
# Guard on driver/t40/tx_isp_t40_recovered.c, code outside #if 0 and outside the #else of #ifdef REGTRACE_KERNEL_TREE_BUILD
# (Kbuild defines it):
# 1. no isp_printf argument that is &__param_str_isp_dual_buf (+N) (the lift mapped stock .rodata+off = __func__ to that anchor);
# 2. no isp_printf whose format is a bare global LCnn (the lift mapped the per-object stock $LCnn to one table);
# 3. every t40_1146_* format gets at least as many arguments as it has conversions;
# 4. spot checks against stock tx-isp-t40.ko (md5 e64d88e9):
#    csi_phy_start 0x9310             isp_printf(2, "... more than 2(%d) mipi sensor Or Index(%d) ...", fn, 75, fn, 75, v0, v1)
#    tx_isp_vin_probe 0x75a8..0x75ec  s3 = lw 92(s2); sp24/sp28 = lbu 2/3(s3)
#    tisp_ae_main_s_max_again 0x2a93c sp16 = a0, sp20 = v0 (max again << 11)
#    subdev_sensor_ops_ioctl 0x8894/0x890c a2 = .rodata+944 "tx_isp_vin_g_register" / +1064 "subdev_sensor_ops_ioctl"
# --mutate: three reverted sites (csi_phy_start args, max_again args, set_input LC3 format) must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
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
for m in re.finditer(r'static const char (t40_1146_\d+)\[\][^=]*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+);',src):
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
    if any('__param_str_isp_dual_buf' in x for x in a[1:]): bad.append('%d &__param_str_isp_dual_buf argument'%ln)
    if len(a)>1 and re.fullmatch(r'(\((const char \*|uintptr_t)\)\s*)?&?LC\d+',a[1]): bad.append('%d bare global %s format'%(ln,a[1]))
    fm=re.search(r'\b(t40_1146_\d+)\b',a[1]) if len(a)>1 else None
    if fm and fm.group(1) in S and len(a)-2<specs(S[fm.group(1)]): bad.append('%d %s: %d args < %d conversions'%(ln,fm.group(1),len(a)-2,specs(S[fm.group(1)])))
def sname(s): return next((k for k,v in S.items() if v==s),None)
spot=[('csi_phy_start',[r'isp_printf\(2, %s, %s, 75, %s, 75, \(uintptr_t\)mipi_sensors, \(uintptr_t\)on_index1\)'%(sname(r'[%s %d] [ %s:%d ] Can not support more than 2(%d) mipi sensor Or Index(%d) set Error\n '),sname('csi_phy_start'),sname('csi_phy_start'))]),
      ('tx_isp_vin_probe',[r'892, \*\(uint8_t \*\)\(\*\(uintptr_t \*\)\(\(char \*\)s2 \+ 92\) \+ 2\), \*\(uint8_t \*\)\(\*\(uintptr_t \*\)\(\(char \*\)s2 \+ 92\) \+ 3\)\)']),
      ('tisp_ae_main_s_max_again',[r'isp_printf\(2, %s, %s, 6118, \(uintptr_t\)max_again, \(uintptr_t\)limit\)'%(sname(r'[%s %d] %d not in range, max_again must between 0~%d\n'),sname('tisp_ae_main_s_max_again'))]),
      ('subdev_sensor_ops_ioctl',[r'a2 = \(uintptr_t\)%s;'%sname('tx_isp_vin_g_register'),r'a2 = \(uintptr_t\)%s;'%sname('subdev_sensor_ops_ioctl')])]
for fn,pats in spot:
    m=re.search(r'^\S[^\n;]*\b%s\([^;{]*\)\s*\n\{(.*?)\n\}'%fn,src,re.S|re.M)
    if not m: bad.append('spot %s: function not found'%fn); continue
    for p in pats:
        if 'None' in p or not re.search(p,m.group(1)): bad.append('spot %s: missing %s'%(fn,p[:80]))
print('\n'.join(bad)); sys.exit(1 if bad else 0)
EOF
}
out=$(run "$f") || { echo "check_t40_printf_1146: failures:"; echo "$out" | head -40; exit 1; }
echo "check_t40_printf_1146: ok (#1146 no __param_str_isp_dual_buf or global-LC isp_printf in compiled T40 code, stock spot checks)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
n=0
for sub in 's/75, (uintptr_t)mipi_sensors, (uintptr_t)on_index1)/75)/' \
	's/6118, (uintptr_t)max_again, (uintptr_t)limit)/6118, \&__param_str_isp_dual_buf)/' \
	's/isp_printf(2, t40_1146_\([0-9]*\), t40_1146_\([0-9]*\), 352,/isp_printf(2, LC3, t40_1146_\2, 352,/'; do
	n=$((n+1)); sed "0,/$(echo "$sub" | cut -d/ -f2)/s/$(echo "$sub" | cut -d/ -f2)/$(echo "$sub" | cut -d/ -f3)/" "$f" > "$tmp/t.c"
	cmp -s "$f" "$tmp/t.c" && { echo "check_t40_printf_1146: mutation $n did not apply"; exit 1; }
	run "$tmp/t.c" >/dev/null && { echo "check_t40_printf_1146: mutation $n not detected"; exit 1; }
done
echo "check_t40_printf_1146: --mutate ok ($n mutations detected)"
