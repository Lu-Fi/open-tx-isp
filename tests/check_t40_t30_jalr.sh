#!/bin/sh
# check_t40_t30_jalr.sh [--mutate] [repo root]   (Lu-Fi/openimp #1131, T40 + T30 part)
# The lifter turned some OEM `jalr` sites into a one-argument isp_printf(a0): print tails lost their format and
# arguments, and two real indirect calls became prints (stock vendor-tx-isp-t40.ko md5 e64d88e9):
# 1. T40 + T30 compiled code: every isp_printf call passes a level constant first, except the repaired OEM print
#    tails marked "#1131: OEM ... print tail" (#1750: t40_ae_sensor_inform_unlocked was exempt as "uncompiled", but
#    it is compiled and live; its one-argument isp_printf(a0) is repaired and the exemption is gone);
# 2. T40 ispcore_core_ops_init 0x190 (OEM 0x7ac68 jalr v0 = private_spin_unlock_irqrestore(s7, flags), #1529) has no print;
# 3. T40 tx_isp_vic_start ends with the stock status (OEM 0x3068 move v0,s1; readable C since #1699), not the print result;
# 4. T30 frame_channel_unlocked_ioctl 0x4fc path calls memcpy (OEM 0x144 jalr v0 = memcpy), not isp_printf; since #1665
#    the dispatcher's tx_isp_t30_frame_reqbufs holds that tail (format type + 32-byte pix copy, no print).
# Since #1138 the KNOWN list is empty: no level-only isp_printf(N) is left in compiled T40 code.  The mutations run on
# a temp copy whose name does not end in t40_recovered.c (KNOWN is skipped there), so each mutation must break a
# check by itself (#1138: the old 3rd mutation only passed because of the 19 KNOWN tails).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
root=${1:-$(dirname "$0")/..}
f40=$root/driver/t40/tx_isp_t40_recovered.c; f30=$root/driver/t30/tx_isp_t30_recovered.c
[ -f "$f40" ] && [ -f "$f30" ] || { echo "usage: $0 [--mutate] [repo root]" >&2; exit 2; }
run() { # $1 t40 file, $2 t30 file
	python3 - "$1" "$2" <<'PYEOF'
import re,sys,bisect
UNCOMPILED=set()  # #1750: no exemption left
# Print tails with a level constant but no format (one-argument isp_printf(N)), stock args listed in
# openimp #1138; the count per function may only shrink.
KNOWN={}  # #1138: the 19 T40 print tails pass the stock format + arguments
seen={}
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
        if line.lstrip().startswith(('*','/*','//')) or re.search(r'\bisp_printf\s*\(\s*(uint32_t|int) level',line) or re.match(r'\s*(static\s+)?int(32_t)? isp_printf\(',line): continue
        i=m.end(); d=1; j=i; first=None
        while d and j<len(src):
            c=src[j]
            if c=='(': d+=1
            elif c==')': d-=1
            if d==1 and c==',' and first is None: first=src[i:j]
            j+=1
        a=(first if first is not None else src[i:j-1]).strip()
        if re.fullmatch(r'(\(uintptr_t\)\s*)?\(?\s*\d\s*\)?',a) and first is not None: continue
        if any('#1131: OEM' in x and 'print tail' in x for x in L[max(0,ln-4):ln]) and first is not None: continue
        k=bisect.bisect_right(starts,m.start())-1; fn=funcs[k][1] if k>=0 else '?'
        if fn in UNCOMPILED: continue
        if first is None and re.fullmatch(r'\d',a) and f.endswith('t40_recovered.c'):
            seen[fn]=seen.get(fn,0)+1
            if seen[fn]<=KNOWN.get(fn,0): continue
        print('%s:%d: isp_printf(%s) in %s (dropped format / unresolved jalr?)' % (f.split('/')[-1],ln,a[:30],fn)); bad=1
s40=open(sys.argv[1]).read(); s30=open(sys.argv[2]).read()
m=re.search(r'\nint64_t ispcore_core_ops_init\(uintptr_t a0, uintptr_t a1\)\n\{\n(.*?)\n\}\n',s40,re.S)   # readable C since openimp #539
if not m or m.group(1).count('private_spin_unlock_irqrestore((uintptr_t)(dev + 276), flags);') != 2 or 'isp_printf)(' in m.group(1):
    print('t40 ispcore_core_ops_init 0x190: expected the unlock jalr (OEM 0x7ac68) and no isp_printf'); bad=1
if not re.search(r'\nint64_t tx_isp_vic_start\(uintptr_t a0, uint32_t a1\)\n\{\n(?:(?!\n\}\n).)*\n    return ret;\n\}\n',s40,re.S):
    print('t40 tx_isp_vic_start: must end with the stock status (OEM move v0,s1; readable C since #1699)'); bad=1
# 4 (readable since #1665): the OEM 0x4fc REQBUFS tail lives in tx_isp_t30_frame_reqbufs (the dispatcher takes REQBUFS;
#    since #2061 through tx_isp_t30_frame_locked = qlock around op(chan, arg); the copy itself is executed in t30_frame_queue_2061_host.py)
m=re.search(r'\nstatic int tx_isp_t30_frame_reqbufs\([^)]*\)\n\{\n(.*?)\n\}\n',s30,re.S)
d=re.search(r'case VIDIOC_REQBUFS:\n\s*ret = tx_isp_t30_frame_locked\(tx_isp_t30_frame_reqbufs, chan, arg\);',s30) and \
  re.search(r'\nstatic long tx_isp_t30_frame_locked\([^{]*\)\n\{\n(?:(?!\n\}\n).)*\n\tret = op\(chan, arg\);\n(?:(?!\n\}\n).)*\n\treturn ret;\n\}\n',s30,re.S)
if not m or not d or 'isp_printf' in m.group(1) or not re.search(r'queue->format\.type = chan->fmt\.type;\n\s*memcpy\(&queue->format\.fmt, &chan->fmt\.pix, sizeof\(chan->fmt\.pix\)\);\n\s*return 0;$',m.group(1)):
    print('t30 frame_channel_unlocked_ioctl 0x4fc: expected memcpy(chan+68, chan+568, 32) (OEM 0x144 jalr v0) in tx_isp_t30_frame_reqbufs'); bad=1
sys.exit(bad)
PYEOF
}
out=$(run "$f40" "$f30") || { echo "check_t40_t30_jalr: #1131 failures:"; echo "$out" | head -40; exit 1; }
echo "check_t40_t30_jalr: ok (#1131 no dropped-format isp_printf / unresolved jalr in compiled T40/T30 code)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for fm in "$f40|s/^        private_spin_unlock_irqrestore((uintptr_t)(dev + 276), flags);\$/&\n        ((uintptr_t (*)(uintptr_t))(uintptr_t)isp_printf)(a0);/" \
	  "$f40|/^int64_t tx_isp_vic_start(uintptr_t a0, uint32_t a1)$/,/^}/s/^    return ret;$/    return isp_printf(0, func);/" \
	  "$f40|s/isp_printf(0, \"%s:%d###vic index %d, vinum is %d, dbus type %d\\\\n\", func, 213, index, a1, bus->dbus_type);/isp_printf(0);/" \
	  "$f40|s/v0 = (uintptr_t \*)(uintptr_t)isp_printf(1, (const char \*)(uintptr_t)a1);/v0 = (uintptr_t *)((uintptr_t (*)(uintptr_t))(uintptr_t)isp_printf)(1);/" \
	  "$f30|s/memcpy(\&queue->format.fmt, \&chan->fmt.pix, sizeof(chan->fmt.pix));/isp_printf((uintptr_t)\&queue->format.fmt);/" \
	  "$f30|/^static int tx_isp_t30_frame_reqbufs(/,/^}/s/memcpy(\&queue->format.fmt, \&chan->fmt.pix, sizeof(chan->fmt.pix));//" \
	  "$f30|s/ret = tx_isp_t30_frame_locked(tx_isp_t30_frame_reqbufs, chan, arg);/ret = frame_channel_unlocked_ioctl_raw(filp, cmd, arg);/" \
	  "$f30|/^static long tx_isp_t30_frame_locked(/,/^}/s/ret = op(chan, arg);/ret = 0;/"; do
	n=$((n + 1)); src=${fm%%|*}; m=${fm#*|}; cp "$f40" "$tmp/t40.c"; cp "$f30" "$tmp/t30.c"
	case $src in *t40*) sed "$m" "$f40" > "$tmp/t40.c";; *) sed "$m" "$f30" > "$tmp/t30.c";; esac
	cmp -s "$f40" "$tmp/t40.c" && cmp -s "$f30" "$tmp/t30.c" && { echo "check_t40_t30_jalr: mutation $n did not apply"; exit 1; }
	run "$tmp/t40.c" "$tmp/t30.c" >/dev/null && { echo "check_t40_t30_jalr: mutation $n not detected"; exit 1; }
done
echo "check_t40_t30_jalr: $n mutations detected"
