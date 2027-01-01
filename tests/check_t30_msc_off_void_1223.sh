#!/bin/sh
# check_t30_msc_off_void_1223.sh [--mutate]   (openimp #539, T30 mscaler_frame_channel_streamoff.isra.0 0x1677c)
#
# The OEM function has no result: $v0 at its returns is register residue (li v0,4 at 0x16780 on the not-streaming
# path, the memset tail call jr t9 at 0x169c4 on the main path) and both stock callers overwrite it (0x16bfc lw v0,
# 0x1729c move v0,zero).  An int-returning readable form made the merge-time auto oracle compare $v0 (298/300
# "return vendor 4 ours 0", integ-1223m-t30).  Source guard: ours is void, so tools/ko_emu/specgen.py derives the
# return kind 'none'.  Vendor part (T30_OEM_KO + mipsel objdump, else SKIP): the four residue / overwrite sites.
# --mutate: the int32_t form must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F30=$H/../driver/t30/tx_isp_t30_recovered.c
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
chk() {  # $1 = source file
	python3 - "$1" "$H/../tools/ko_emu" <<'EOF'
import re, sys
sys.path.insert(0, sys.argv[2])
import specgen
src = open(sys.argv[1]).read()
defs = re.findall(r'^([^\n;{}#]*?)\bmscaler_frame_channel_streamoff_isra_0\(struct tx_isp_t30_subdev_pad \*pad\)\n\{', src, re.M)
if len(defs) != 1:
    print('check_t30_msc_off_void_1223: definition not found (%d)' % len(defs)); sys.exit(1)
k = specgen.kind_ret(defs[0])
if k != 'none':
    print('check_t30_msc_off_void_1223: return kind %r (%r), want none' % (k, defs[0].strip())); sys.exit(1)
EOF
}
chk "$F30" || exit 1
if [ $mut = 1 ]; then
	sed 's/^void mscaler_frame_channel_streamoff_isra_0(struct tx_isp_t30_subdev_pad \*pad)$/int32_t mscaler_frame_channel_streamoff_isra_0(struct tx_isp_t30_subdev_pad *pad)/' "$F30" > "$W/m.c"
	cmp -s "$F30" "$W/m.c" && { echo "check_t30_msc_off_void_1223: mutant not applied"; exit 1; }
	chk "$W/m.c" >/dev/null && { echo "check_t30_msc_off_void_1223: int32_t mutant survived"; exit 1; }
fi
OD=${MIPS_OBJDUMP:-$(ls /mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump 2>/dev/null | head -1)}
if [ -z "$T30_OEM_KO" ] || [ ! -r "$T30_OEM_KO" ] || [ ! -x "$OD" ]; then
	echo "check_t30_msc_off_void_1223: source ok; SKIP (vendor sites not checked: T30_OEM_KO / objdump missing)"
	exit 0
fi
"$OD" -d --no-show-raw-insn "$T30_OEM_KO" --start-address=0x16780 --stop-address=0x172a0 > "$W/d" 2>/dev/null
for p in '16780:	li	v0,4' '169c4:	jr	t9' '16bfc:	lw	v0,312(s0)' '1729c:	move	v0,zero'; do
	grep -qF "   $p" "$W/d" || { echo "check_t30_msc_off_void_1223: vendor site missing: $p"; exit 1; }
done
echo "check_t30_msc_off_void_1223: ok (source void, mutate=$mut, 4 vendor sites)"
