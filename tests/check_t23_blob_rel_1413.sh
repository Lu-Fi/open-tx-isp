#!/bin/sh
# check_t23_blob_rel_1413.sh [--mutate] [driver/t23]   (openimp #1413)
#
# Stock tx-isp-t23.ko initialises 20 words of the ADR/defog OEM .data blob through .rel.data (the ADR *_now and
# defog *_now pointers); our byte image (oemd_blob_data_2c120) holds only the raw addends.
# t23_adrlift_blob_relocate (tx_isp_t23_adr_oem_glue.inc) writes the real addresses once at module init
# (init_module).  Guard:
#  - the relocation table holds exactly the 20 frozen {stock word, target} pairs below (from the stock
#    .rel.data; with T23_OEM_KO set they are re-read from the vendor module and must match),
#  - the active branch of init_module calls t23_adrlift_blob_relocate before it registers anything; it used to be
#    called by tx_isp_init, which the shipped module does not contain (openimp #2562).
# tools/ko_emu/oracle_t23_adr_deep.py uses the driver's relocation instead of its own fix-up and checks every
# vendor .rel.data word of the blob.  --mutate: a dropped call or a changed / missing entry must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t23}
[ -f "$d/tx_isp_t23_adr_oem_glue.inc" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
WANT='2ee98:13d4c 2ee9c:13d70 2eea0:13d94 2eea4:13db8 2eea8:13ddc 2eeac:13e00 2eeb0:13e24 2eeb4:2eec4
2eeb8:2eef0 2eebc:2ef2c 2eec0:2efa0 2f8b0:32cbc 2f8b4:32d60 2f8b8:32db4 2f8bc:13f54 2f8c0:13f78
2f8c4:13f9c 2f8c8:13fc0 2f8cc:13fe4 2f8d0:14008'
if [ -r "${T23_OEM_KO:-}" ] && python3 -c "import elftools" 2>/dev/null; then
	got=$(python3 - "$T23_OEM_KO" <<'PY'
import struct, sys
from elftools.elf.elffile import ELFFile
e = ELFFile(open(sys.argv[1], 'rb')); data = e.get_section_by_name('.data').data()
rs = e.get_section_by_name('.rel.data'); st = e.get_section(rs['sh_link']); out = []
for r in rs.iter_relocations():
    o = r['r_offset']
    if not 0x2c120 <= o < 0x2c120 + 28064: continue
    s = st.get_symbol(r['r_info_sym'])
    t = s['st_value'] + (struct.unpack_from('<I', data, o)[0] if s['st_info']['type'] == 'STT_SECTION' else 0)
    out.append('%x:%x' % (o, t))
print(' '.join(out))
PY
)
	# the frozen list is from the ko of the T23 lift (md5 8237acb1..., tests/oracle_local_defaults.sh); another stock build
	# (e.g. the T23DL image ko 5da49680) has a shifted .data and fails here (openimp #1646): name the md5 in the failure
	[ "$(echo $got)" = "$(echo $WANT)" ] || { echo "check_t23_blob_rel_1413: stock .rel.data differs from the frozen list (T23_OEM_KO md5 $(md5sum "$T23_OEM_KO" | cut -c1-8), list from 8237acb1): $got"; exit 1; }
fi
run() {  # $1 = driver dir
	have=$(awk '/^static const uint32_t t23_adrlift_blob_rel\[20\]\[2\] = \{$/ {p=1; next} p && /^\};/ {exit} p' "$1/tx_isp_t23_adr_oem_glue.inc" |
		grep -oE '\{ 0x[0-9a-f]+, 0x[0-9a-f]+ \}' | sed -E 's/\{ 0x([0-9a-f]+), 0x([0-9a-f]+) \}/\1:\2/')
	[ "$(echo $have)" = "$(echo $WANT)" ] ||
		{ echo "check_t23_blob_rel_1413: relocation table differs from the stock .rel.data list"; return 1; }
	awk '/^int32_t __init init_module\(void\)$/ {p=1; next} p && /^}/ {exit}
		p && /return|_register|_init\(/ && !/^    regtrace_framechan_done_init/ {exit}
		p && /^#/ && !/^#ifdef REGTRACE_KERNEL_TREE_BUILD$/ {exit} p' "$1/tx_isp_t23_core.c" |
		grep -q '^    t23_adrlift_blob_relocate();' ||
		{ echo "check_t23_blob_rel_1413: init_module does not relocate the OEM blob before the first registration"; return 1; }
	return 0
}
run "$d" || exit 1
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = file, $3 = sed script
		n=$((n + 1)); rm -rf "$W/d"; mkdir "$W/d"; cp "$d/tx_isp_t23_adr_oem_glue.inc" "$d/tx_isp_t23_core.c" "$W/d/"
		sed -i "$3" "$W/d/$2"
		if run "$W/d" > /dev/null; then echo "check_t23_blob_rel_1413: mutant '$1' survived"; m=1; fi
	}
	mutant nocall tx_isp_t23_core.c 's/^    t23_adrlift_blob_relocate();.*$/    ;/'
	mutant deadcaller tx_isp_t23_core.c '/^    t23_adrlift_blob_relocate();/d; s/^    interface = private_driver_get_interface();/    t23_adrlift_blob_relocate();\n&/'
	mutant late tx_isp_t23_core.c '/^    t23_adrlift_blob_relocate();/d; s/^    ret = regtrace_register_real_platforms();/&\n    t23_adrlift_blob_relocate();/'
	mutant entry tx_isp_t23_adr_oem_glue.inc 's/{ 0x2f8b0, 0x32cbc }/{ 0x2f8b0, 0x32cc0 }/'
	mutant missing tx_isp_t23_adr_oem_glue.inc 's/{ 0x2f8d0, 0x14008 },//'
	[ $m = 0 ] || exit 1
	echo "check_t23_blob_rel_1413: ok ($n/$n mutants killed)"
	exit 0
fi
echo "check_t23_blob_rel_1413: ok"
