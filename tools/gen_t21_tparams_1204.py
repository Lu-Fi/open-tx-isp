#!/usr/bin/env python3
# usage: gen_t21_tparams_1204.py <vendor tx-isp-t21.ko> <driver/t21/tx_isp_t21_recovered.c>  (writes mid_init.txt + patch_<obj>.txt in cwd)
# Generate the T21 tparams 0x4000..0x663f defaults + pointer patches from the vendor ko (openimp #1204)
import re, struct, sys
from elftools.elf.elffile import ELFFile
ko, src = sys.argv[1], sys.argv[2]
e=ELFFile(open(ko,'rb')); st=e.get_section_by_name('.symtab'); data=e.get_section_by_name('.data').data()
rel=e.get_section_by_name('.rel.data'); rst=e.get_section(rel['sh_link'])
sym={s.name:s for s in st.iter_symbols() if s.name in ('tparams','tparams_day','tparams_night')}
s=open(src).read(); ok=True; patches={}
for n in ('tparams','tparams_day','tparams_night'):
    b=sym[n]['st_value']; rr=[]
    for r in rel.iter_relocations():
        o=r['r_offset']-b
        if 0<=o<0x6640:
            t=rst.get_symbol(r['r_info_sym']).name; add=struct.unpack_from('<I',data,r['r_offset'])[0]
            assert t==n,(n,t); rr.append((o,add))
    rr.sort()
    # check the existing prefix patches against the vendor addends
    for o,add in rr:
        if o<0x4000:
            line='*(const void **)((char *)%s + 0x%x) = (const void *)((char *)((char *)&%s + 0x%x));'%(n,o,n,add)
            if line not in s: ok=False; print('PREFIX PATCH MISMATCH',n,hex(o),hex(add))
    patches[n]=[(o,add) for o,add in rr if o>=0x4000]
raw=bytearray(data[sym['tparams']['st_value']:sym['tparams']['st_value']+0x6640])
for o,_ in [(o,a) for o,a in patches['tparams']]: raw[o:o+4]=b'\0\0\0\0'
for o,_ in [(o,a) for o in []]: pass
pre=bytearray(raw[:0x4000])
for n in patches: assert [o for o,_ in patches[n]]==[o for o,_ in patches['tparams']]
print('prefix_ok',ok,'mid_patches',len(patches['tparams']))
# prefix relocation slots are zero in our init data
m=re.search(r'tparams_prefix_init\[0x4000\] __initconst = \{(.*?)\};',s,re.S)
ours=bytes(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})\b',m.group(1)))
vp=bytearray(data[sym['tparams']['st_value']:sym['tparams']['st_value']+0x4000])
for r in rel.iter_relocations():
    o=r['r_offset']-sym['tparams']['st_value']
    if 0<=o<0x4000: vp[o:o+4]=b'\0\0\0\0'
print('our prefix == vendor prefix (reloc slots zeroed):', ours==bytes(vp))
mid=raw[0x4000:0x6640]
rows=[]
for i in range(0,len(mid),16):
    rows.append('    '+', '.join('0x%02x'%x for x in mid[i:i+16])+',')
open('mid_init.txt','w').write('\n'.join(rows)+'\n')
for n in patches:
    open('patch_%s.txt'%n,'w').write(''.join('    *(const void **)((char *)%s + 0x%x) = (const void *)((char *)((char *)&%s + 0x%x));\n'%(n,o,n,a) for o,a in patches[n]))
