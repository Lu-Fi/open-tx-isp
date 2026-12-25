#!/bin/sh
# check_t21_t23_jalr.sh [--mutate] [repo root]   (Lu-Fi/openimp #1131)
# The lifter resolved unresolved jalr targets (ops/callbacks) to address 0 of the stock .text = isp_printf, and
# .text references to an anchor symbol (&slock_af_hist +- N on T23).  Guard on driver/t23/tx_isp_t23_core.c and
# driver/t21/tx_isp_t21_recovered.c (code outside #if 0):
# 1. every isp_printf call passes a level constant first, except the repaired OEM print tails that pass the
#    register level a0 (marked "#1131: OEM print tail") and functions on the UNCOMPILED list below;
# 2. no &slock_af_hist +- N is called and every one left in apical_isp_core_ops_s/g_ctrl is immediately
#    overwritten by the resolved handler (marked "kept for the unit layout");
# 3. spot checks against the stock ko (md5 5f3ea370 / 61a560d5): T23 ivdc_core_ops_ioctl calls the core op,
#    streamoff calls __vb2_queue_cancel, T21 sensor_set_mode calls info->notify.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
root=${1:-$(dirname "$0")/..}
f23=$root/driver/t23/tx_isp_t23_core.c; f21=$root/driver/t21/tx_isp_t21_recovered.c
[ -f "$f23" ] && [ -f "$f21" ] || { echo "usage: $0 [--mutate] [repo root]" >&2; exit 2; }
run() { # $1 t23 file, $2 t21 file
	python3 - "$1" "$2" <<'EOF'
import re,sys,bisect
# Lifted statics that are not compiled into the module (no symbol in the object, openimp #1129/#1131 survey);
# their jalr sites are left for the de-lift.  Remove a name when the function is wired or rewritten.
UNCOMPILED={'ae0_tune2','csi_set_on_lanes','frame_chan_event','ispcore_pad_event_handle','ivdc_disable_irq',
 'ivdc_enable_irq','ivdc_pad_event_handle','proc_ivdc_writel','sub_68e08','subdev_sensor_ops_set_input',
 'tisp_code_tuning_release','tisp_s_adr_enable','tisp_set_sensor_integration_time_short','tisp_vic_mmap',
 'tiziano_ae_dump','tiziano_awb_dump','tiziano_load_parameters','tx_isp_enable_irq_1','tx_isp_video_link_destroy_isra_9',
 'vic_core_ops_ioctl_1','subdev_sensor_ops_set_input_collapsed'}
bad=0
for f in sys.argv[1:]:
    src=open(f).read(); L=src.split('\n'); dead=set(); st=[]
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
        i=m.end(); d=1; j=i; first=None
        while d and j<len(src):
            c=src[j]
            if c=='(': d+=1
            elif c==')': d-=1
            if d==1 and c==',' and first is None: first=src[i:j]
            j+=1
        a=(first if first is not None else src[i:j-1]).strip()
        if re.fullmatch(r'(\(uintptr_t\)\s*)?\(?\s*\d\s*\)?',a): continue
        if any('#1131: OEM print tail' in x for x in L[max(0,ln-4):ln]): continue
        k=bisect.bisect_right(starts,m.start())-1; fn=funcs[k][1] if k>=0 else '?'
        if fn in UNCOMPILED: continue
        print('%s:%d: isp_printf(%s, ...) in %s (unresolved jalr?)' % (f.split('/')[-1],ln,a[:30],fn)); bad=1
    for m in re.finditer(r'&slock_af_hist\)?\s*[-+]\s*\d+',src):
        ln=src.count('\n',0,m.start())+1
        if ln in dead: continue
        if 'kept for the unit layout' in L[ln-1] and '#1131: OEM .text' in L[ln]: continue
        k=bisect.bisect_right(starts,m.start())-1; fn=funcs[k][1] if k>=0 else '?'
        if fn in UNCOMPILED: continue
        print('%s:%d: .text reference &slock_af_hist +- N in %s' % (f.split('/')[-1],ln,fn)); bad=1
t23=open(sys.argv[1]).read(); t21=open(sys.argv[2]).read()
for need,msg in (('(uintptr_t)val0)(ctx, direction);','T23 ivdc_core_ops_ioctl does not call the core op'),
                 ('fn(ctx, 0x2000015, (uintptr_t)&val);','T23 irq thread does not call the sensor op')):
    if need not in t23: print(msg); bad=1
# streamoff: any direct call form of __vb2_queue_cancel (lifted 's0 + 0x24' or the readable '&chan->vbq' after a de-lift);
# the anchor-relative .text jump of the old lift is caught by the &slock_af_hist scan above.
if not re.search(r'\n[ \t]+__vb2_queue_cancel\((s0 \+ 0x24|c \+ 0x24|\(uintptr_t\)&chan->vbq)\);', t23): print('T23 streamoff does not call __vb2_queue_cancel'); bad=1
# readable form since the de-lift (openimp #539): the hook is loaded from info->notify and called with the event
if 'notify = core ? info->notify : NULL;' not in t21 or 'notify(core, 0x200000b, &notify_mode)' not in t21: print('T21 sensor_set_mode does not call info->notify'); bad=1
sys.exit(bad)
EOF
}
out=$(run "$f23" "$f21") || { echo "check_t21_t23_jalr: #1131 failures:"; echo "$out" | head -80; exit 1; }
echo "check_t21_t23_jalr: ok (#1131 no unresolved-jalr isp_printf / .text anchor calls in compiled T21/T23 code)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for fm in "$f21|s/notify = core ? info->notify : NULL;/notify = core ? (void *)isp_printf : NULL;/" \
	  "$f23|s/^\([ \t]*\)__vb2_queue_cancel(\(s0 + 0x24\|c + 0x24\|(uintptr_t)\&chan->vbq\));/\1((void (*)(uintptr_t))((uintptr_t)\&slock_af_hist - 10580))(\2);/" \
	  "$f23|s/fn(ctx, 0x2000015, (uintptr_t)\&val);/isp_printf(ctx, 0x2000015, (uintptr_t)\&val);/"; do
	n=$((n + 1)); src=${fm%%|*}; m=${fm#*|}; cp "$f23" "$tmp/t23.c"; cp "$f21" "$tmp/t21.c"
	case $src in *t23*) sed "$m" "$f23" > "$tmp/t23.c";; *) sed "$m" "$f21" > "$tmp/t21.c";; esac
	cmp -s "$f23" "$tmp/t23.c" && cmp -s "$f21" "$tmp/t21.c" && { echo "check_t21_t23_jalr: mutation $n did not apply"; exit 1; }
	run "$tmp/t23.c" "$tmp/t21.c" >/dev/null && { echo "check_t21_t23_jalr: mutation $n not detected"; exit 1; }
done
echo "check_t21_t23_jalr: $n mutations detected"
