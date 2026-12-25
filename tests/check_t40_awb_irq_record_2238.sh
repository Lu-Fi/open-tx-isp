#!/bin/sh
# check_t40_awb_irq_record_2238.sh [--mutate]   (openimp #2238, same class as T41 #2193)
#
# tisp_event_push copies a 48-byte record (struct tisp_event_record).  Stock tisp_awb_main_interrupt_static
# (tx-isp-t40.ko 0x31ad0) builds it at sp+16 of its 80-byte frame: 0x31b50 li v0,14 / 0x31b54 sw v0,24(sp) (event id at
# +8), 0x31b6c a1 = sp+16.  The lift pushed a 40-byte uint32_t ev[10], so 8 stack bytes behind it went into the queued
# node.  Binary guard on OUR object: memset(rec, 0, 48), id 14 stored at rec+8, a1 = rec for tisp_event_push.  The
# vendor stores no other word (no vendor oracle can see bytes 12..47, they are uninitialised there), so this guard is
# the proof.  --mutate: a 40-byte record, a wrong id and a pointer to the id word, each compiled, must fail the guard.
# Inputs: T40_OEM_KO + T40_RECOVERED_O or T40_KBUILD_CMD (oracle_local_defaults.sh), else SKIP (T40_ORACLE_STRICT=1: fail).
mut=0; [ "$1" = "--mutate" ] && mut=1
cd "$(dirname "$0")" || exit 2
. ./oracle_local_defaults.sh
N=check_t40_awb_irq_record_2238
H=$(pwd); R=$(cd .. && pwd); F=$R/driver/t40/tx_isp_t40_recovered.c
T=$(mktemp -d "${TMPDIR:-/tmp}/t40ev.XXXXXX"); trap 'rm -rf "$T"' EXIT
skip() { echo "$N: SKIP ($1)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0; }
grep -qF '    struct tisp_event_record ev;   /* 48 bytes: stock 0x31b6c a1 = sp+16 (#2238) */' "$F" ||
	{ echo "$N: tisp_awb_main_interrupt_static does not push a struct tisp_event_record"; exit 1; }
OD=${MIPS_OBJDUMP:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}
[ -x "$OD" ] || skip "no mipsel objdump"
[ -r "${T40_OEM_KO:-}" ] || skip "T40_OEM_KO missing"
"$OD" -d --no-show-raw-insn "$T40_OEM_KO" --start-address=0x31b50 --stop-address=0x31b70 > "$T/v" 2>/dev/null
for p in '   31b50:	li	v0,14' '   31b54:	sw	v0,24(sp)' '   31b6c:	addiu	a1,sp,16'; do
	grep -qF "$p" "$T/v" || { echo "$N: vendor site missing: $p"; exit 1; }
done
# judge OBJ: rc 0 = record pushed like stock
judge() {
	"$OD" -dr --no-show-raw-insn --disassemble=tisp_awb_main_interrupt_static "$1" 2>/dev/null |
		sed -n '/<tisp_awb_main_interrupt_static>:/,$p' > "$T/d"
	python3 - "$T/d" <<'EOF'
import re, sys
txt = open(sys.argv[1]).read()
# window: the instructions between the memset call setup and the tisp_event_push jalr
blk = txt.split('R_MIPS_LO16\ttisp_event_push')
if len(blk) < 2 or 'memset' not in blk[0]:
    print('no memset + tisp_event_push'); sys.exit(1)
body = blk[0][blk[0].rfind('R_MIPS_HI16\tmemset'):] + '\n'.join(blk[1].split('\n')[:4])
m0 = re.search(r'addiu\ta0,sp,(\d+)', body); sz = re.search(r'li\ta2,(\d+)', body)
a1 = re.search(r'addiu\ta1,sp,(\d+)', body); idv = re.search(r'li\t(v\d|a\d|t\d),14\n', body)
if not (m0 and sz and a1 and idv):
    print('pattern missing (memset a0/a2, a1, li 14)'); sys.exit(1)
st = re.search(r'sw\t%s,(\d+)\(sp\)' % idv.group(1), body)
base = int(m0.group(1))
ok = int(sz.group(1)) == 48 and int(a1.group(1)) == base and st and int(st.group(1)) == base + 8
print('memset sp+%d len %s, a1 sp+%s, id 14 at sp+%s' % (base, sz.group(1), a1.group(1), st.group(1) if st else '-'))
sys.exit(0 if ok else 1)
EOF
}
O=${T40_RECOVERED_O:-}
if [ -z "$O" ] || [ $mut = 1 ]; then
	[ -r "${T40_KBUILD_CMD:-}" ] || skip "T40_RECOVERED_O / T40_KBUILD_CMD missing"
fi
if [ -z "$O" ]; then
	sh ./t40_recovered_o.sh "$T/ours.o" > "$T/b.log" 2>&1 || { echo "$N: T40 object does not build"; tail -3 "$T/b.log"; exit 1; }
	O=$T/ours.o
fi
out=$(judge "$O") || { echo "$N: FAIL ours: $out"; exit 1; }
echo "$N: ok ($out)"
[ $mut = 1 ] || exit 0
# mutant tree: links to everything of this tree, a mutated driver/t40/tx_isp_t40_recovered.c, own copy of the builder
M=$T/m; mkdir -p "$M/driver/t40" "$M/tests"
for e in "$R"/*; do case ${e##*/} in driver | tests) ;; *) ln -s "$e" "$M/${e##*/}" ;; esac; done
for e in "$R"/driver/*; do [ "${e##*/}" = t40 ] || ln -s "$e" "$M/driver/${e##*/}"; done
for e in "$R"/driver/t40/*; do ln -s "$e" "$M/driver/t40/${e##*/}"; done
cp t40_recovered_o.sh "$M/tests/"
n=0; k=0
kill1() {
	n=$((n + 1)); rm -f "$M/driver/t40/tx_isp_t40_recovered.c"
	sed "$2" "$F" > "$M/driver/t40/tx_isp_t40_recovered.c"
	cmp -s "$F" "$M/driver/t40/tx_isp_t40_recovered.c" && { echo "$N: mutant $1 not applied"; return; }
	sh "$M/tests/t40_recovered_o.sh" "$T/m.o" > "$T/mb.log" 2>&1 || { echo "$N: mutant $1 does not build (no proof)"; return; }
	if r=$(judge "$T/m.o"); then echo "$N: mutant $1 SURVIVED ($r)"; else k=$((k + 1)); echo "$N: mutant $1 killed ($r)"; fi
}
kill1 rec40 's|^    struct tisp_event_record ev;   /\* 48 bytes.*$|    struct { uint32_t link[2]; uint32_t event_id; uint32_t w[7]; } ev;|'
kill1 id13 's|^        ev.event_id = 14;   /\* stock 0x31b54|        ev.event_id = 13;   /* stock 0x31b54|'
kill1 ptrid 's|^        (void)tisp_event_push(0, (uintptr_t)&ev);$|        (void)tisp_event_push(0, (uintptr_t)\&ev.event_id);|'
echo "$N: $k/$n mutations killed"
[ $k = $n ] && [ $n -gt 0 ] || exit 1
