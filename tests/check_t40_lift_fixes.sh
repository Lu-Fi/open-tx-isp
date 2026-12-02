#!/bin/sh
# check_t40_lift_fixes.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #1116 #1121 #1122 #1119)
# Source guard for T40 lift bugs fixed against the stock tx-isp-t40.ko (md5 e64d88e9):
# 1. #1116 every isp_printf(level, fmt, ...) with a literal or LCnn format passes at least as many arguments as the
#    format has conversions (the lift dropped the 5th+ stack arguments: vsnprintf then read a garbage %s).  The only
#    allowed short site is the OEM's own "Info[VIC2_MDAM_IRQ] : channel[%d]" (OEM 0x57d8 passes nothing; an int).
# 2. #1116 ispcore_interrupt_service_routine reads 0x16170 / 0x16188 / 0x167f4 and tests ext(r1,8,4) (OEM 0x7bd3c).
# 3. #1122 ispcore_slake_module pulses 0x24 bit 0 with the read value (OEM 0x7b6c8: write(r | 1), write(r & ~1)),
#    never the address of system_reg_read that the lift kept in a2.
# 4. #1121 csi_phy_start dual-MIPI picks channel (ch1 empty or MIPI ? 1 : 2) (OEM 0x9618 movn).
# 5. #1119 a successful sensor stream on/off sets the VIN state word vin + 0x138 + vinum * 4 to 4 / 3 (OEM vin_s_stream
#    0x16e74; isp-w00 prints the sensor lines only at 4) and vin + 0x38 holds the isp-w00 fops (OEM 0x7628).
# 6. #1119 option b (beyond vendor, user OK): isp-fs prints the open frame ring counters (display only).
# --mutate: each check must also fail on a one-line mutation of the source.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }

run() { # $1 = source file; prints failures, returns 1 on any
	src=$1; bad=0
	short=$(python3 - "$src" <<'EOF'
import re,sys
src=open(sys.argv[1]).read()
lc={}
for m in re.finditer(r'static const char (LC\d+|t40_pf_\d+)\[\][^=]*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+);',src):
    lc[m.group(1)]=''.join(re.findall(r'"((?:[^"\\]|\\.)*)"',m.group(2)))
def specs(f): return len(re.findall(r'%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?[diouxXcspn]',f.replace('%%','')))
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
    fm=parts[1]; mm=re.search(r'\b(LC\d+|t40_pf_\d+)\b',fm)
    if mm and mm.group(1) in lc: f=lc[mm.group(1)]
    elif fm.startswith('"'): f=''.join(re.findall(r'"((?:[^"\\]|\\.)*)"',fm))
    else: continue
    if len(parts)-2<specs(f) and not f.startswith('Info[VIC2_MDAM_IRQ] : channel[%d]'):
        print('line %d: %r specs %d args %d' % (src.count('\n',0,m.start())+1, f[:60], specs(f), len(parts)-2))
EOF
)
	[ -n "$short" ] && { echo "check_t40_lift_fixes: #1116 isp_printf with fewer arguments than conversions:"; echo "$short" | head -5; bad=1; }
	body=$(awk '/^int64_t ispcore_interrupt_service_routine\(uintptr_t a0\)$/{p=1} p{print} p&&/^}/{exit}' "$src")
	echo "$body" | grep -q 'a3 = (uint32_t \*)((isr_r1 >> 8) & 0xf);' && echo "$body" | grep -q 'isr_r2 >> 8) & 0xf)' ||
		{ echo "check_t40_lift_fixes: #1116 ISR dl/y/uv print does not use ext(r1,8,4) / ext(r2,8,4)"; bad=1; }
	body=$(awk '/^int32_t ispcore_slake_module\(uintptr_t a0\)$/{p=1} p{print} p&&/^}/{exit}' "$src")
	echo "$body" | grep -q 'system_reg_write)(36, r24 | 1);' && echo "$body" | grep -q 'system_reg_write)(36, r24 & (-2));' ||
		{ echo "check_t40_lift_fixes: #1122 ispcore_slake_module does not pulse 0x24 with the read value"; bad=1; }
	echo "$body" | grep -q '(36, (uintptr_t)a2 & (-2))' && { echo "check_t40_lift_fixes: #1122 0x24 gets the stale a2 (function address)"; bad=1; }
	body=$(awk '/^int64_t csi_phy_start\(uintptr_t a0, uint32_t a1\)$/{p=1} p{print} p&&/^}/{exit}' "$src")
	echo "$body" | grep -A2 'attr = T40_CSI_CH_ATTR(priv, 1);' | grep -q 'second = 2;' && echo "$body" | grep -q 'attr != NULL && attr->dbus_type != 1' ||
		{ echo "check_t40_lift_fixes: #1121 csi_phy_start dual-MIPI does not pick channel 2 for a non-MIPI channel 1"; bad=1; }
	body=$(awk '/^static int regtrace_sensor_call_video_stream\(int enable, int vinum\)$/{p=1} p{print} p&&/^}/{exit}' "$src")
	echo "$body" | grep -q 'vin_state = (int32_t \*)((char \*)proc_sd\[0\] + 0x138 + vinum \* 4);' && echo "$body" | grep -q '\*vin_state = 4;' ||
		{ echo "check_t40_lift_fixes: #1119 sensor stream on does not set the VIN state word (isp-w00) to 4"; bad=1; }
	body=$(awk '/^int tx_isp_vin_probe\(struct platform_device \*pdev\)$/{p=1} p{print} p&&/^}/{exit}' "$src")
	echo "$body" | grep -q '__asm__("la %0, t40_isp_proc_fops" : "=r"(v1));' ||
		{ echo "check_t40_lift_fixes: #1119 vin + 0x38 does not get the isp-w00 fops"; bad=1; }
	body=$(awk '/^noinline int t40_isp_framesource_show\(struct seq_file \*m, void \*v\)$/{p=1} p{print} p&&/^}/{exit}' "$src")
	echo "$body" | grep -q 'push = T40_BSS_ADDR(regtrace_irq_frame_done_queue_push_count);' && echo "$body" | grep -q 'seq_printf(m, "the output buffers is: %d\\n", push\[i\]);' ||
		{ echo "check_t40_lift_fixes: #1119 isp-fs does not print the open frame ring counters"; bad=1; }
	return $bad
}

run "$f" || exit 1
echo "check_t40_lift_fixes: ok (#1116 printf args, ISR dl print, #1122 slake 0x24, #1121 dual-MIPI channel, #1119 VIN state + fops)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
n=0
for m in 's/, 2689, \(t40_pf_[0-9]*\), 2689, v1); }/, 2689, \1, 2689); }/' \
	 's/a3 = (uint32_t \*)((isr_r1 >> 8) \& 0xf);/a3 = a3;/' \
	 's/(36, r24 \& (-2));/(36, (uintptr_t)a2 \& (-2));/' \
	 's/        second = 2;/        second = 1;/' \
	 's/            \*vin_state = 4;/            *vin_state = 3;/' \
	 's/__asm__("la %0, t40_isp_proc_fops" : "=r"(v1));/v1 = (uint32_t *)0xd1c;/' \
	 's/"the output buffers is: %d\\n", push\[i\]);/"the output buffers is: %d\\n", *(int32_t *)(ch + 0x2f8));/'; do
	n=$((n + 1))
	sed "$m" "$f" > "$tmp/m.c"
	cmp -s "$f" "$tmp/m.c" && { echo "check_t40_lift_fixes: mutation $n did not apply"; exit 1; }
	run "$tmp/m.c" >/dev/null && { echo "check_t40_lift_fixes: mutation $n not detected"; exit 1; }
done
echo "check_t40_lift_fixes: $n mutations detected"
