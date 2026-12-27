#!/bin/sh
# check_t40_ram_2505.sh [--mutate]: openimp #2505, T40 module RAM: source guard for the objects that were lifter
# stand-ins of 16..64 KB (stock sizes now) and for the addresses that depended on them.  With T40_KBUILD_CMD the
# object is also built with one section per datum and checked for addresses outside their object
# (t40_data_bounds.py); with T40_OEM_KO + T40_RECOVERED_NOINL_O the eight corrected functions run against stock
# (tools/ko_emu/oracle_t40_ram_2505.py).
H=$(cd "$(dirname "$0")" && pwd)
SRC=${SRC:-$H/../driver/t40/tx_isp_t40_recovered.c}
guard() {
	python3 - "$1" <<'P'
import re, sys
s = open(sys.argv[1], encoding='latin-1').read(); bad = 0
def need(rx, msg, n=1):
    global bad
    if len(re.findall(rx, s)) != n: print('check_t40_ram_2505: ' + msg); bad = 1
need(r'\nstatic uintptr_t tparamsN\[2\];', 'tparamsN is one bank pointer per sensor')
need(r'\nstatic unsigned char csi_cmd_buf\[32\]', 'csi_cmd_buf 32 bytes (stock)')
need(r'int small = count < 0x21;', 'longer isp-w01 writes use kmalloc (stock 0x8ef8: sltiu 33)')
need(r'\nstatic unsigned char vic_cmd_buf\[32\]', 'vic_cmd_buf 32 bytes (stock)')
need(r'\nstatic struct file_operations isp_csi_fops;', 'isp_csi_fops is one file_operations')
need(r'\nstatic unsigned char data_a84b8\[8\]', 'custom AWB flags: 2 words')
need(r'\nstatic unsigned char data_a8698\[2\];', 'gamma LUT write counters: 2 bytes')
need(r'\n#define REGTRACE_TX_ISP_CONTEXT_SIZE \(0x0c \+ 308\)', 'module object: stock size')
need(r'__asm__\("__bss_start"\)|data_a80a4\[|static char bss_data\[', 'placeholder without a user is back', 0)
need(r'sizeof\(\s*tparamsN\s*\)|&tparamsN \+ \(\(uintptr_t\)vinum << ', 'bank address scaled by an object size', 0)
# .bss objects of 4 KB and more (outside comments): only the frame-channel context
big = [(m[1], eval(m[2])) for m in re.finditer(r'\nstatic (?:unsigned char|char|uint8_t|uintptr_t|u?int32_t|u32|int) (\w+)\[(0x[0-9a-fA-F]+|\d+)\](?: __attribute__\(\(\w+(?:\(\d+\))?\)\))?;', s)]
code = re.sub(r'/\*.*?\*/', '', s, flags=re.S)
for n, k in big:
    if k >= 4096 and len(re.findall(r'(?<![.\w])%s\b' % n, code)) > 1:
        print('check_t40_ram_2505: %s[%d] is used and larger than any stock .bss object' % (n, k)); bad = 1
sys.exit(bad)
P
}
guard "$SRC" || { echo "check_t40_ram_2505: FAIL"; exit 1; }
if [ "${1:-}" = --mutate ]; then
	T=$(mktemp -d) || exit 1
	trap 'rm -rf "$T"' EXIT
	n=0
	while IFS= read -r m; do
		[ -n "$m" ] || continue
		sed "$m" "$SRC" >"$T/m.c"
		cmp -s "$SRC" "$T/m.c" && { echo "check_t40_ram_2505: mutant changes nothing: $m"; exit 1; }
		guard "$T/m.c" >/dev/null && { echo "check_t40_ram_2505: mutant survived: $m"; exit 1; }
		n=$((n + 1))
	done <<'M'
s/^static uintptr_t tparamsN\[2\];/static uintptr_t tparamsN[0x4000];/
s/^static unsigned char csi_cmd_buf\[32\]/static unsigned char csi_cmd_buf[0x10000]/
s/^static unsigned char csi_cmd_buf\[32\]/static unsigned char csi_cmd_buf[16]/
s/int small = count < 0x21;/int small = count < 0x41;/
s/^static unsigned char vic_cmd_buf\[32\]/static unsigned char vic_cmd_buf[0x10000]/
s/^static struct file_operations isp_csi_fops;/static unsigned char isp_csi_fops[16384];/
s/^static unsigned char data_a84b8\[8\]/static unsigned char data_a84b8[4]/
s/^static unsigned char data_a8698\[2\]/static unsigned char data_a8698[16384]/
s/(0x0c + 308)/0x4000/
s/^static unsigned char g_abs_b436c\[4\]/static unsigned char g_abs_b436c[16384]/
s/^    bank_word = tparamsN\[vinum\];/    bank_word = *(uint32_t *)((char *)\&tparamsN + (vinum << 2) * sizeof(tparamsN));/
M
	echo "check_t40_ram_2505: $n mutants killed"
fi
if [ -r "${T40_KBUILD_CMD:-}" ] && python3 -c "import elftools" 2>/dev/null; then
	O=$(mktemp -d) || exit 1
	sh "$H/t40_recovered_o.sh" --datasections "$O/d.o" && python3 "$H/t40_data_bounds.py" "$O/d.o"
	rc=$?
	rm -rf "$O"
	[ $rc = 0 ] || { echo "check_t40_ram_2505: FAIL (data bounds)"; exit 1; }
elif [ -n "${T40_ORACLE_STRICT:-}" ]; then
	echo "check_t40_ram_2505: T40_KBUILD_CMD missing"
	exit 1
fi
if [ -r "${T40_OEM_KO:-}" ] && [ -r "${T40_RECOVERED_NOINL_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	python3 "$H/../tools/ko_emu/oracle_t40_ram_2505.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-30}" || {
		echo "check_t40_ram_2505: FAIL (oracle)"
		exit 1
	}
elif [ -n "${T40_ORACLE_STRICT:-}" ]; then
	echo "check_t40_ram_2505: T40_OEM_KO / T40_RECOVERED_NOINL_O / unicorn missing"
	exit 1
else
	echo "check_t40_ram_2505: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
fi
echo "check_t40_ram_2505: ok"
