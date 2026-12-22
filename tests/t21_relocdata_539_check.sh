#!/bin/sh
# t21_relocdata_539_check.sh   (Lu-Fi/openimp#539 / #1769, T21 de-lift translator Fable AJ)
# The parameter directory of tparams / tparams_day / tparams_night is linked by t21_tparams_link_directory()
# (entry i -> object + 0x6640 + 4 * words of the entries before it) instead of 1224 generated pointer stores, and
# the three pointers of tparams that the lift had resolved to adr_light_end / adr_gam_y / coc_kneepoint_pow are
# the vendor ones again (tx-isp-t21.ko .rel.data: 409 R_MIPS_32 per object against the object itself).
# Source guard (always): key lines + the loop modelled on the directory in tparams_prefix_init must give the
# frozen vendor list (sha256 of "slot addend" for the 409 relocations of tparams at .data 0xa50).
# Oracle (T21_OEM_KO + T21_RECOVERED_O + unicorn/pyelftools, else SKIP): tools/ko_emu/oracle_t21_relocdata.py runs
# our init_module in Unicorn: 3 * 0x6640 bytes and 3 * 409 pointers equal the vendor .data + .rel.data.
# Second part (same issue): the 28 ops tables / descriptors / resources / link set that the lift kept as byte arrays
# and patched with 130 run-time pointer stores are typed objects with static initialisers.  Source guard: no raw
# pointer store is left in regtrace_patch_relocated_data() and the initialiser block has the digest that was proven
# by the oracle (after an intended change: run the oracle with --all, then update DATA_SHA).  Oracle --all: all 44
# vendor data objects that hold pointers equal ours word by word, same sizes (own differences listed in the tool).
# --mutate: every source mutant must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_recovered.c
ORA=$H/../tools/ko_emu/oracle_t21_relocdata.py
guard() {
	python3 - "$1" <<'PY'
import sys, re, hashlib
VENDOR_SHA = '25e3741b0cfc0d49642d40d99434a1d1c4258c459759171f6de1ecff9e5cfa15'
DATA_SHA = '028b788c9e81cefaefc13cc08bac7c43f83f84b14a80598027738a68756b4a41'
s = open(sys.argv[1]).read(); bad = []
need = (
 'struct t21_tp_dir_entry {\n\tchar name[0x30];\n\tu32 word30;',
 '\tu32 word34;',
 '\tu32 words;\t\t/* table length in 32-bit words */\n\tconst void *data;',
 '#define T21_TP_DIR_ENTRIES\t409\n',
 'static void __init t21_tparams_link_directory(unsigned char *obj)\n{\n\tstruct t21_tp_dir_entry *dir = (struct t21_tp_dir_entry *)obj;\n\tsize_t table = T21_TP_DIR_ENTRIES * sizeof(*dir);\n',
 '\tBUILD_BUG_ON(sizeof(*dir) != 0x40);\n',
 '\tfor (i = 0; i < T21_TP_DIR_ENTRIES; i++) {\n\t\tdir[i].data = obj + table;\n\t\ttable += dir[i].words * sizeof(u32);\n\t}\n}\n',
 '    memcpy(tparams, tparams_prefix_init, sizeof(tparams_prefix_init));\n    memcpy(tparams_day, tparams_prefix_init, sizeof(tparams_prefix_init));\n    memcpy(tparams_night, tparams_prefix_init, sizeof(tparams_prefix_init));\n    t21_tparams_link_directory(tparams);\n    t21_tparams_link_directory(tparams_day);\n    t21_tparams_link_directory(tparams_night);\n',
)
for n in need:
    if n not in s: bad.append('missing: ' + n.strip().split('\n')[0])
# no other store into the three objects in the linking function
a = s.find('static void __init regtrace_patch_relocated_data(void)\n{')
body = s[a:s.index('\n}\n', a)] if a >= 0 else ''
if not body: bad.append('regtrace_patch_relocated_data missing')
for l in body.split('\n'):
    if re.search(r'\btparams(_day|_night)?\b', l) and not re.search(r'^    (memcpy|t21_tparams_link_directory)\(tparams(_day|_night)?[,)]', l):
        bad.append('extra tparams store: ' + l.strip())
if '*(const void **)((char *)' in body: bad.append('raw pointer store in regtrace_patch_relocated_data')
x = s.find('/* VIC (isp-w02) */'); y = s.find('/*\n * Parameter directory at the start of each tparams object')
if x < 0 or y < x: bad.append('typed module data block missing')
elif hashlib.sha256(re.sub(r'[ \t]+', ' ', s[x:y]).encode()).hexdigest() != DATA_SHA:
    bad.append('typed module data block changed: run tools/ko_emu/oracle_t21_relocdata.py --all, then update DATA_SHA')
m = re.search(r'tparams_prefix_init\[0x6640\] __initconst = \{(.*?)\};', s, re.S)
b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})\b', m.group(1))) if m else b''
if len(b) != 0x6640: bad.append('tparams_prefix_init not 0x6640 bytes')
else:
    table = 0x6640; t = ''
    for i in range(409):
        t += '%x %x\n' % (i * 0x40 + 0x3c, table)
        table += 4 * int.from_bytes(b[i * 0x40 + 0x38:i * 0x40 + 0x3c], 'little')
    if hashlib.sha256(t.encode()).hexdigest() != VENDOR_SHA: bad.append('directory pointers differ from the vendor relocations')
    if table != 0x15380: bad.append('tables end at %#x, object size is 0x15380' % table)
for x in bad: print('  ' + x)
sys.exit(1 if bad else 0)
PY
}
if [ "$1" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf $T' EXIT; n=0
	while IFS= read -r m; do
		[ -n "$m" ] || continue
		sed "$m" "$SRC" > $T/m.c
		cmp -s "$SRC" $T/m.c && { echo "FAIL: mutation does not apply: $m"; exit 1; }
		if guard $T/m.c > /dev/null 2>&1; then echo "FAIL: mutation survived: $m"; exit 1; fi
		n=$((n + 1))
	done <<'MUT'
s/table += dir\[i\]\.words \* sizeof(u32);/table += dir[i].words * sizeof(u16);/
s/^#define T21_TP_DIR_ENTRIES\t409$/#define T21_TP_DIR_ENTRIES\t408/
s/size_t table = T21_TP_DIR_ENTRIES \* sizeof(\*dir);/size_t table = 0;/
s/dir\[i\]\.data = obj + table;/dir[i].data = tparams + table;/
/^    t21_tparams_link_directory(tparams_night);$/d
s/^    t21_tparams_link_directory(tparams_night);$/&\n    *(const void **)((char *)tparams + 0xcbc) = (const void *)\&adr_light_end;/
s/^\tu32 word34;/\tu16 word34;/
0,/^    0x54, 0x49, 0x53, 0x50, 0x5f, 0x50, 0x41, 0x52, 0x41, 0x4d, 0x5f, 0x41, 0x45, 0x5f, 0x50, 0x41,$/{/^    0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,$/s/0x14/0x15/}
s/^\t\.init = tx_isp_vin_init,$/\t.reset = tx_isp_vin_init,/
s/{ "isp-m0", T21_LINK_PAD_OUTPUT, 1 }, { "isp-fs", T21_LINK_PAD_OUTPUT, 1 }, 0x50 }/{ "isp-m0", T21_LINK_PAD_OUTPUT, 1 }, { "isp-fs", T21_LINK_PAD_OUTPUT, 2 }, 0x50 }/
s/^    isp_framesource_fops\.owner = THIS_MODULE;$/&\n    *(const void **)((char *)\&vic_core_ops + 0x4) = (const void *)\&vic_core_ops_init;/
MUT
	echo "t21_relocdata_539: $n/$n mutations killed"
	exit 0
fi
guard "$SRC" || { echo "FAIL: t21_relocdata_539 source guard"; exit 1; }
echo "t21_relocdata_539: source guard PASS (409 directory pointers = vendor relocations, typed module data)"
if [ -r "${T21_OEM_KO:-}" ] && [ -r "${T21_RECOVERED_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	python3 "$ORA" "$T21_OEM_KO" "$T21_RECOVERED_O" --all || { echo "FAIL: t21_relocdata_539 oracle"; exit 1; }
else
	echo "t21_relocdata_539: oracle SKIP (T21_OEM_KO / T21_RECOVERED_O / unicorn missing)"
fi
