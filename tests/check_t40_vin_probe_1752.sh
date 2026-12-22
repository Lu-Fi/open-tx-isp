#!/bin/sh
# check_t40_vin_probe_1752.sh [--mutate]   (openimp #1752, #539)
# T40 tx_isp_vin_probe: the lift scaled two offsets by 4 (pointer-typed register), so the VIN mutex was initialised at
# VIN + 1184 and the sensor list head pointed to VIN + 1104, both outside the 352-byte allocation.  The function is
# readable C on a typed struct now.  Source guard on driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant
# must fail.  Behaviour proof: tools/ko_emu/oracle_t40_vin_probe_539.py (device inside a 2048-byte block, any store
# outside the 352 bytes shows) when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the source guard (a SKIP
# is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_vin_probe_1752: $f not readable"; exit 1; }
src() {
	body=$(awk '/^struct t40_vin_stream_dev \{$/{p=1} /^int tx_isp_vin_probe\(struct platform_device \*pdev\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_vin_probe_1752: function not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_vin_probe_1752: $what"; r=1; }
	done <<'LIST'
1@sensor list is not at +0x114@    uint8_t reserved_084[0x110 - 0x84];
1@sensor list is not at +0x114@    void *self;                                 /* +0x110
1@sensor list head is not a list_head after self@    struct list_head sensors;                   /* +0x114
1@mutex is not at +0x128 (16 bytes)@    uint8_t lock[0x138 - 0x128];
1@device is not 352 bytes@    uint8_t reserved_14c[0x160 - 0x14c];
1@allocation is not the struct size@    vin = private_kmalloc(sizeof(*vin), GFP_KERNEL);
1@mutex init is not on the struct field (#1752)@    private_raw_mutex_init((struct mutex *)vin->lock, "&vin->mlock", &t40_mutex_key);
1@list head is not initialised to itself (#1752)@    INIT_LIST_HEAD(&vin->sensors);
1@input count is not 1@    vin->input_num = 1;
1@subdev init failure does not free the device@        private_kfree(vin);
1@driver data is not the device@    private_platform_set_drvdata(pdev, vin);
0@pointer-typed register locals are back@uintptr_t *s0
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_vin_probe_1752: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_vin_probe_1752: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_vin_probe_1752: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^    private_raw_mutex_init((struct mutex \*)vin->lock, /    private_raw_mutex_init((struct mutex *)((uintptr_t *)vin + 296), /
s/^    INIT_LIST_HEAD(&vin->sensors);//
s/^    uint8_t reserved_084\[0x110 - 0x84\];/    uint8_t reserved_084[0x114 - 0x84];/
s/^    uint8_t lock\[0x138 - 0x128\];/    uint8_t lock[0x13c - 0x128];/
s/^    vin = private_kmalloc(sizeof(\*vin), GFP_KERNEL);/    vin = private_kmalloc(348, GFP_KERNEL);/
s/^        private_kfree(vin);//
MUT
	echo "check_t40_vin_probe_1752: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_vin_probe_1752: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_vin_probe_539.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" 2>&1)
echo "$out" | grep -q '^RESULT: PASS$' || { echo "$out" | tail -6; echo "check_t40_vin_probe_1752: oracle FAIL"; exit 1; }
echo "check_t40_vin_probe_1752: oracle ok (stock == ours)"
