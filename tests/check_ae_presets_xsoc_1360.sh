#!/bin/sh
# check_ae_presets_xsoc_1360.sh [--mutate] [driver]   (Lu-Fi/openimp#1360, cross-SoC check of #1358)
# The vendor builds the AE / AWB contexts once per core init (EnableSensor, before EnableTuning) and every
# tuning set writes into them at once.  T40: the block init (tisp_main_init -> AE / AWB main init) runs at the
# first ch0 stream on of the session, so the tuning ioctl keeps the sets made before it (t40_pset_record,
# also when the tuning object is missing: return 0 instead of -ENODEV), t40_pset_replay puts them back through
# the same ioctl after the block init (stream on and the delayed frame-done work), the replay does not record
# itself, the last tx-isp close clears the log.  T31 / T21 / T30 / T41: the context is built in
# ispcore_core_ops_init like the vendor (T31 once per init flag, T21/T30/T41 in the vendor core ops slot).
# Gets of that window read the last kept set of the same id back (t40_pset_get; read-after-write only, not the
# vendor's live context: the block init is not moved to the core init).
# --mutate: each listed mutation must fail the guard.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t40/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver]" >&2; exit 2; }
F=check_ae_presets_xsoc_1360
run() {
	c=$1/t40/tx_isp_t40_recovered.c
	io=$(awk '/^static long regtrace_isp_m0_default_tuning_ioctl\(unsigned int cmd, unsigned long arg\)$/ {p=1} p{print} p&&/^}/{exit}' "$c")
	echo "$io" | grep -q 'pset = t40_pset_wanted(&ctrl);' || { echo "$F: T40 tuning ioctl does not check for an early set"; return 1; }
	echo "$io" | grep -q 't40_pset_record(&ctrl);' || { echo "$F: T40 tuning ioctl does not record early sets"; return 1; }
	echo "$io" | grep -B1 -A2 'if (pset)$' | grep -q 'return 0;' || { echo "$F: T40 early set before the tuning object still -ENODEV"; return 1; }
	w=$(awk '/^static bool t40_pset_wanted\(/ {p=1} p{print} p&&/^}/{exit}' "$c")
	echo "$w" | grep -q 'c->dir == 0' || { echo "$F: T40 records getters"; return 1; }
	echo "$w" | grep -q '!READ_ONCE(regtrace_isp_block_init_ran)' || { echo "$F: T40 records after the block init"; return 1; }
	echo "$w" | grep -q 'READ_ONCE(t40_pset_replayer) != current' || { echo "$F: T40 replay records its own sets"; return 1; }
	r=$(awk '/^static void t40_pset_replay\(const char \*where\)$/ {p=1} p{print} p&&/^}/{exit}' "$c")
	echo "$r" | grep -q 'set_fs(KERNEL_DS);' || { echo "$F: T40 replay without KERNEL_DS (copy_from_user of the kept payload)"; return 1; }
	echo "$r" | grep -q 'regtrace_isp_m0_default_tuning_ioctl(' || { echo "$F: T40 replay does not use the tuning ioctl"; return 1; }
	echo "$r" | grep -q 'WRITE_ONCE(t40_pset_replayer, current);' || { echo "$F: T40 replay not marked"; return 1; }
	echo "$r" | grep -q 'if (!READ_ONCE(regtrace_isp_block_init_ran))' || { echo "$F: T40 replay before the block init"; return 1; }
	grep -q '^        t40_pset_replay("streamon");' "$c" || { echo "$F: T40 no replay after the stream-on block init"; return 1; }
	grep -q '^    t40_pset_replay("frame-done-work");' "$c" || { echo "$F: T40 no replay after the delayed block init"; return 1; }
	awk '/^static int regtrace_tx_isp_release\(/ {p=1} p{print} p&&/^}/{exit}' "$c" | grep -q 't40_pset_clear();' \
		|| { echo "$F: T40 log not cleared at the last close"; return 1; }
	# T40 gets of the same window read the last set back (read-after-write, not the vendor's live context)
	echo "$io" | grep -A1 'else if (t40_pset_get(&ctrl, &ret))' | grep -q 'return ret;' || { echo "$F: T40 early get does not read the kept sets"; return 1; }
	g=$(awk '/^static int t40_pset_get\(/ {p=1} p{print} p&&/^}/{exit}' "$c")
	echo "$g" | grep -q 'for (i = t40_pset_n; i-- > 0; ) {' || { echo "$F: T40 early get not from the last set"; return 1; }
	echo "$g" | grep -q 't40_pset_log\[i\].c.vinum == c->vinum' || { echo "$F: T40 early get ignores the channel"; return 1; }
	echo "$g" | grep -q 't40_pset_log\[i\].len >= sz' || { echo "$F: T40 early get copies a short set"; return 1; }
	awk '/^static u32 t40_pset_get_size\(/ {p=1} p{print} p&&/^}/{exit}' "$c" | grep -q 'case 0x08000024U: return 0x34;' || { echo "$F: T40 early get size table changed"; return 1; }
	# the other SoCs: context built at core init, as the vendor
	grep -q 'if (!tisp_initialized) {' "$1/t31/tx_isp_core.c" && grep -q 'ret = tisp_init(&sensor_info, isp_dev->sensor_name);' "$1/t31/tx_isp_core.c" \
		|| { echo "$F: T31 tisp_init no longer once per core init"; return 1; }
	grep -q 'ispcore_subdev_core_ops + 0x4) = (const void \*)&ispcore_core_ops_init;' "$1/t41/tx_isp_t41_recovered.c" \
		|| { echo "$F: t41 ispcore_core_ops_init not in the vendor core ops slot"; return 1; }
	# T30 (readable since #1665): same slot store through T30_RELOC; the macro must stay the plain store
	grep -qF '#define T30_RELOC(obj, off, target)	(*(const void **)((char *)(obj) + (off)) = (const void *)(target))' "$1/t30/tx_isp_t30_recovered.c" \
		&& grep -qF 'T30_RELOC(ispcore_subdev_core_ops, 0x4, &ispcore_core_ops_init);' "$1/t30/tx_isp_t30_recovered.c" \
		|| { echo "$F: t30 ispcore_core_ops_init not in the vendor core ops slot"; return 1; }
	# T21: the ops table is a typed static initialiser (openimp #539), .init is the vendor slot +0x4
	awk '/^static const struct t21_subdev_core_ops_view ispcore_subdev_core_ops = \{/ {p=1} p{print} p&&/^};/{exit}' "$1/t21/tx_isp_t21_recovered.c" \
		| grep -q '^	\.init = ispcore_core_ops_init,$' || { echo "$F: t21 ispcore_core_ops_init not in the vendor core ops slot"; return 1; }
	return 0
}
run "$d" || exit 1
echo "$F: ok (T40 early sets kept + replayed after the block init; T31/T21/T30/T41 context at core init)"
[ $mut = 1 ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
n=0
for m in 't40/tx_isp_t40_recovered.c@    if (pset)
        t40_pset_record(&ctrl);@    if (pset)
        ;' \
	 't40/tx_isp_t40_recovered.c@        if (pset)
            return 0;@        if (0)
            return 0;' \
	 't40/tx_isp_t40_recovered.c@           !READ_ONCE(regtrace_isp_block_init_ran) &&@' \
	 't40/tx_isp_t40_recovered.c@ &&
           READ_ONCE(t40_pset_replayer) != current;@;' \
	 't40/tx_isp_t40_recovered.c@        set_fs(KERNEL_DS);@        ;' \
	 't40/tx_isp_t40_recovered.c@        t40_pset_replay("streamon");@        ;' \
	 't40/tx_isp_t40_recovered.c@    t40_pset_replay("frame-done-work");@    ;' \
	 't40/tx_isp_t40_recovered.c@        t40_pset_clear();   /* #1360@        ;   /* #1360' \
	 't40/tx_isp_t40_recovered.c@    for (i = t40_pset_n; i-- > 0; ) {@    for (i = 0; i < t40_pset_n; i++) {' \
	 't40/tx_isp_t40_recovered.c@            t40_pset_log[i].d && t40_pset_log[i].len >= sz) {@            t40_pset_log[i].d) {' \
	 't40/tx_isp_t40_recovered.c@    case 0x08000024U: return 0x34;@    case 0x08000024U: return 0x38;' \
	 't31/tx_isp_core.c@            if (!tisp_initialized) {@            if (1) {' \
	 't41/tx_isp_t41_recovered.c@ispcore_subdev_core_ops + 0x4) = (const void *)&ispcore_core_ops_init;@ispcore_subdev_core_ops + 0x4) = (const void *)0;' \
	 't30/tx_isp_t30_recovered.c@T30_RELOC(ispcore_subdev_core_ops, 0x4, &ispcore_core_ops_init);@T30_RELOC(ispcore_subdev_core_ops, 0x8, &ispcore_core_ops_init);' \
	 't30/tx_isp_t30_recovered.c@((char *)(obj) + (off)) = (const void *)(target))@((char *)(obj) + (off) + 4) = (const void *)(target))' \
	 't21/tx_isp_t21_recovered.c@	.init = ispcore_core_ops_init,@	.reset = ispcore_core_ops_init,'; do
	for s in t40 t31 t21 t30 t41; do mkdir -p "$T/$s"; done
	cp "$d"/t40/tx_isp_t40_recovered.c "$T/t40/"; cp "$d"/t31/tx_isp_core.c "$T/t31/"
	for s in t21 t30 t41; do cp "$d/$s/tx_isp_${s}_recovered.c" "$T/$s/"; done
	f=${m%%@*}; r=${m#*@}; from=${r%%@*}; to=${r#*@}
	python3 -c 'import sys; p, a, b = sys.argv[1:4]; s = open(p).read(); assert a in s, a; open(p, "w").write(s.replace(a, b, 1))' "$T/$f" "$from" "$to" 2>/dev/null \
		|| { echo "$F: mutation did not apply: $from"; exit 1; }
	run "$T" >/dev/null && { echo "$F: mutation survived: $from"; exit 1; }
	n=$((n + 1))
done
echo "$F: --mutate ok ($n/16)"
