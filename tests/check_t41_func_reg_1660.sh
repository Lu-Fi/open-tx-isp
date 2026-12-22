#!/bin/sh
# check_t41_func_reg_1660.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1660, residue of #1139 on T41)
# The lift built some isp_printf __func__ arguments in a register variable from a lost %hi base:
# `s6 = (uintptr_t)s4 + 1192` with s4 never set (0x4a8) or `s7 = s5 + 1220` with s5 = &__pow2_lut.
# Guard on driver/t41/tx_isp_t41_recovered.c (code outside #if 0): no variable passed to isp_printf may be
# assigned "<var> + N" where <var> is never set in that function (only its "= 0" declaration) or holds
# &__pow2_lut; spot check: stock tx-isp-t41.ko .rodata+1192/+1220 are the names of the two vin PM functions.
# --mutate: reverting either fixed site must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
run() {
	python3 - "$1" <<'PY'
import re,sys
L=open(sys.argv[1]).read().split('\n'); st=[]; dead=set()
for i,l in enumerate(L):
    t=l.strip()
    if t.startswith('#if'): st.append(t.startswith('#if 0') or bool(st and st[-1]))
    elif t.startswith('#else') and st: st[-1]=(not st[-1]) if not (len(st)>1 and st[-2]) else True
    elif t.startswith('#endif') and st: st.pop()
    elif st and st[-1]: dead.add(i)
# known open site (#1660): tx_isp_vic_start a2 = s6 + 664 (stock .rodata+664), function owned by another de-lift
ALLOW={'tx_isp_vic_start'}; known=[]
bad=[]; i=0
while i<len(L):
    if re.match(r'^[A-Za-z_].*\w\(.*\)\s*$',L[i]) and i+1<len(L) and L[i+1]=='{':
        j=i+1
        while j<len(L) and L[j]!='}': j+=1
        fn=re.search(r'(\w+)\(',L[i]).group(1)
        body=[(k,L[k]) for k in range(i,j) if k not in dead]
        asg={}
        for k,l in body:
            for m in re.finditer(r'\b([sav]\d|t\d)\s*=\s*([^;=][^;]*);',l):
                asg.setdefault(m.group(1),[]).append((k,m.group(2).strip()))
        pr=' '.join(l for k,l in body if 'isp_printf' in l)
        for v,lst in asg.items():
            for k,rhs in lst:
                m=re.match(r'^(?:\(uintptr_t\))?\s*([sav]\d)\s*\+\s*(\d+)$',rhs)
                if not m or m.group(1)==v or not re.search(r'\b%s\b'%v,pr): continue
                src=[r for _,r in asg.get(m.group(1),[])]
                if all(r=='0' for r in src) or any(re.match(r'^(\(uintptr_t\))?\s*&__pow2_lut$',r) for r in src):
                    (known if fn in ALLOW else bad).append('%d %s: %s = %s' % (k+1,fn,v,rhs))
        i=j
    i+=1
for b in known: print('KNOWN (#1660)', b)
for b in bad: print('FAIL', b)
sys.exit(1 if bad else 0)
PY
}
run "$f" || exit 1
grep -q 'isp_printf(0, t41_1139_10, t41_1139_15, 712);' "$f" && grep -q 'isp_printf(0, t41_1139_10, t41_1139_16, 682);' "$f" || { echo "FAIL: vin PM __func__ sites (#1660) not fixed"; exit 1; }
ko=${T41_VENDOR_KO:-/mnt/NVMe/git/scratch-clones/session-110bf918/audit/delift/vendor-ko/tx-isp-t41.ko}
if [ -r "$ko" ] && command -v python3 >/dev/null; then
	python3 - "$ko" <<'PY' || exit 1
import sys
from elftools.elf.elffile import ELFFile
d=ELFFile(open(sys.argv[1],'rb')).get_section_by_name('.rodata').data()
s=lambda o: d[o:d.index(b'\0',o)].decode()
ok = s(1192)=='tx_isp_vin_suspend_module' and s(1220)=='tx_isp_vin_resume_module'
print('stock .rodata+1192/+1220:', s(1192), s(1220)); sys.exit(0 if ok else 1)
PY
fi
if [ $mut = 1 ]; then
	t=$(mktemp -d); n=0
	for m in 's|isp_printf(0, t41_1139_10, t41_1139_15, 712);|s7 = s5 + 1220; isp_printf(0, t41_1139_10, s7, 712);|' 's|isp_printf(0, t41_1139_10, t41_1139_16, 682);|s6 = (uintptr_t)s4 + 1192; isp_printf(0, t41_1139_10, s6, 682);|'; do
		sed "$m" "$f" > $t/tx_isp_t41_recovered.c
		if run $t/tx_isp_t41_recovered.c >/dev/null; then echo "MUTANT SURVIVED: $m"; rm -rf $t; exit 1; fi; n=$((n+1))
	done; rm -rf $t; echo "mutants killed: $n"
fi
echo "check_t41_func_reg_1660: OK"
