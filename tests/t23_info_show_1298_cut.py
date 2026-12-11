# openimp #1298: cuts the mbus-name switch of the lifted T23 isp_info_show.isra.1 into a host C harness (prints "code LCn" for 0..65535).
import sys,re
src=open(sys.argv[1]).read().split('\n')
a=next(i for i,l in enumerate(src) if 'static int32_t isp_info_show_isra_1(uintptr_t ctx)' in l and not l.endswith(';'))
s=next(i for i in range(a,len(src)) if 'val0 = *(uint32_t *)((char *)sv3 + 244);' in src[i])
e=next(i for i in range(s,len(src)) if src[i].startswith('isp_info_show_isra_10x4d0:'))
body=src[s+1:e]
out=['#include <stdint.h>','#include <stdio.h>','#define LIFT_LIKELY(x) (x)','static char LCs[64];']
out+=['#define LC%d LCs[%d]'%(i,i) for i in range(64)]
out+=['int sw(uintptr_t v){ uintptr_t val0=v; uint32_t val1=0; uintptr_t *sv0=0; uintptr_t *sv3=0;']
out+=body
out+=['isp_info_show_isra_10x4d0: return (char*)sv0-LCs; }','int main(){for(uintptr_t v=0;v<65536;v++)printf("%lu %d\\n",(unsigned long)v,sw(v));return 0;}']
open(sys.argv[2],'w').write('\n'.join(out))
