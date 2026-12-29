#!/bin/sh
# check_t41_ram_2505.sh [--mutate]: openimp #2505, T41 module RAM, source guard:
# - tx_isp_t41_recovered.c has every local include and all its code in a plain-inline region (tx_isp_plain_inline.h),
#   and no kernel header inside one but those already read outside (their inlines stay always_inline);
# - no copy of the vendor .rodata is embedded; the tables taken from it have the stock words (crc32 of the vendor bytes).
H=$(cd "$(dirname "$0")" && pwd)
D=$H/../driver
guard() {
	python3 -I - "$1" <<'P'
import glob, os, re, struct, sys, zlib
d = sys.argv[1]; bad = 0
def rd(f): return open(os.path.join(d, f), encoding='latin-1').read()
def fail(m):
    global bad
    print('check_t41_ram_2505: ' + m); bad = 1
h = rd('include/tx_isp/tx_isp_plain_inline.h')
if not re.search(r'#pragma push_macro\("inline"\)\n#undef inline\n#define inline __attribute__\(\(unused\)\) notrace\n', h):
    fail('tx_isp_plain_inline.h does not take always_inline from "inline"')
on = False; seen = set(); n = 0
for i, l in enumerate(rd('t41/tx_isp_t41_recovered.c').split('\n'), 1):
    if l == '#include "../include/tx_isp/tx_isp_plain_inline.h"':
        if on: fail('line %d: region opened twice' % i)
        on = True; continue
    if l == '#pragma pop_macro("inline")':
        if not on: fail('line %d: region closed twice' % i)
        on = False; continue
    m = re.match(r'\s*#\s*include\s*([<"])([^>"]+)', l)
    if m and m[1] == '<':
        if on: fail('line %d: kernel header <%s> inside a plain-inline region' % (i, m[2]))
        seen.add(m[2])
    elif (m or re.match(r'(static|int|void|u?int\d+_t|struct|bool)\b', l)) and not on and not l.endswith(';'):
        fail('line %d outside the plain-inline region: %s' % (i, l[:60]))
    n += 1
if not on: fail('the code of tx_isp_t41_recovered.c is not in a plain-inline region')
for w in ('linux/types.h', 'linux/errno.h', 'linux/string.h', 'linux/math64.h'):
    if w not in seen: fail('<%s> is first read inside a region' % w)
alltext = ''.join(open(p, encoding='latin-1').read() for p in sorted(glob.glob(d + '/t41/*.[ch]') + glob.glob(d + '/t41/*.inc')))
for m in re.finditer(r'\nstatic const (?:u8|uint8_t|unsigned char)[^\n=]*?(\w+)\[(\d+)\][^\n=]*=', alltext):
    if int(m[2]) >= 4096: fail('%s[%s]: a .rodata image is embedded again' % (m[1], m[2]))
def tab(name, f, fmt, cnt, crc):
    m = re.search(r'static const u\d+ %s\[(\d+)\] = \{([^}]*)\}' % name, rd(f))
    v = [int(x, 0) for x in m[2].replace('\n', ' ').split(',') if x.strip()] if m else []
    if not m or int(m[1]) != cnt or len(v) != cnt: return fail('%s: %d words expected' % (name, cnt))
    c = zlib.crc32(struct.pack('<%d%s' % (cnt, fmt), *v))
    if c != crc: fail('%s: crc %#x, stock %#x' % (name, c, crc))
tab('t41ae_pow2_tab', 't41/tx_isp_t41_ae_c.inc', 'I', 33, 0x86f62be2)
tab('t41dfg_wei24_base', 't41/tx_isp_t41_dfg_rodata.inc', 'H', 24, 0x95807290)
tab('t41dfg_ring_base', 't41/tx_isp_t41_dfg_rodata.inc', 'H', 63, 0x2f558bdc)
sys.exit(bad)
P
}
guard "$D" || { echo "check_t41_ram_2505: FAIL"; exit 1; }
if [ "${1:-}" = --mutate ]; then
	T=$(mktemp -d) || exit 1
	trap 'rm -rf "$T"' EXIT
	n=0
	while IFS='|' read -r f m; do
		[ -n "$f" ] || continue
		rm -rf "$T/d"; mkdir -p "$T/d/include/tx_isp"; cp -r "$D/t41" "$T/d/t41"
		cp "$D/include/tx_isp/tx_isp_plain_inline.h" "$T/d/include/tx_isp/"
		sed "$m" "$D/$f" >"$T/d/$f"
		cmp -s "$D/$f" "$T/d/$f" && { echo "check_t41_ram_2505: mutant changes nothing: $m"; exit 1; }
		guard "$T/d" >/dev/null 2>&1 && { echo "check_t41_ram_2505: mutant survived: $m"; exit 1; }
		n=$((n + 1))
	done <<'M'
include/tx_isp/tx_isp_plain_inline.h|/^#undef inline/d
include/tx_isp/tx_isp_plain_inline.h|s/notrace$/notrace __attribute__((always_inline))/
t41/tx_isp_t41_recovered.c|\,^#include "../include/tx_isp/tx_isp_plain_inline.h",d
t41/tx_isp_t41_recovered.c|/^#include <asm.uaccess.h>/{n;d}
t41/tx_isp_t41_recovered.c|/^#pragma pop_macro/d
t41/tx_isp_t41_recovered.c|/^#include <linux.math64.h>/d
t41/tx_isp_t41_ae_c.inc|s/0x4166c34c/0x4166c34d/
t41/tx_isp_t41_dfg_rodata.inc|s/ 23792,/ 23793,/
t41/tx_isp_t41_dfg_rodata.inc|s/ 40368,/ 0,/
t41/tx_isp_t41_vae_gen.inc|1i static const u8 vae_rodata[15760] __aligned(8) = { 0 };
M
	echo "check_t41_ram_2505: $n mutants killed"
fi
echo "check_t41_ram_2505: ok"
