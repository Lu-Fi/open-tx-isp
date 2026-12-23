#!/bin/sh
# check_fncache_objkey_1825.sh [--mutate]   (Lu-Fi/openimp #1825 follow-up)
# The per-function oracle cache key (tools/ko_emu/oracle_auto.py fn_keys) must change when (a) the compiled bytes of
# the function change (inlined static callee, flags, compiler: oracle_fncache.object_digests), (b) the vendor ko changes
# (already hashed) or (c) the harness changes (ko_emu.HARNESS_VERSION, bumped with the #1825 CPU-context fix).
# Check: object_digests on two tiny objects that differ only in f_fault (tests/ko_emu_ctxreset_1825.py --elf): f_fault
# differs, f_ref is equal; fn_keys mixes the digest and HARNESS_VERSION into every key and reuses nothing without an object.
# --mutate: each of those pieces removed in a copy must fail.
cd "$(dirname "$0")" || exit 2
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "check_fncache_objkey_1825: SKIP (python3 unicorn/pyelftools)"; exit 0; }
D=$(mktemp -d "${TMPDIR:-/tmp}/fnk1825.XXXXXX"); trap 'rm -rf "$D"' EXIT
python3 ./ko_emu_ctxreset_1825.py --elf "$D/a.o" break && python3 ./ko_emu_ctxreset_1825.py --elf "$D/b.o" lw-unmapped || { echo "check_fncache_objkey_1825: FAIL object"; exit 1; }
chk() {	# $1 = tools/ko_emu dir
	python3 - "$1" "$D/a.o" "$D/b.o" <<'EOF' || return 1
import sys; sys.path.insert(0, sys.argv[1]); import oracle_fncache as fc
a, b = fc.object_digests(sys.argv[2]), fc.object_digests(sys.argv[3])
ok = set(a) == {"f_fault", "f_ref"} and a["f_fault"] != b["f_fault"] and a["f_ref"] == b["f_ref"]
print("object_digests:", "ok" if ok else "BAD %r %r" % (a, b)); sys.exit(0 if ok else 1)
EOF
	src=$(sed -n '/^def fn_keys(/,/^def /p' "$1/oracle_auto.py")
	echo "$src" | grep -q "^def fn_keys(a, src, rows, obj=None):" &&
		echo "$src" | grep -q "if not obj or not os.path.exists(obj):" && echo "$src" | grep -A1 "if not obj or not os.path.exists(obj):" | grep -q "return None" &&
		echo "$src" | grep -q "hs.update(ko_emu.HARNESS_VERSION.encode())" &&
		echo "$src" | grep -q "keys\[fn\] + extra + objd.get(fn, 'absent')" || { echo "fn_keys: object digest / harness version / no-object rule missing"; return 1; }
	grep -q "fkeys = fn_keys(a, src, allrows, obj)" "$1/oracle_auto.py" || { echo "fn_keys called without the unit object"; return 1; }
	grep -q "^HARNESS_VERSION = '" "$1/ko_emu.py" || { echo "no ko_emu.HARNESS_VERSION"; return 1; }
}
o=$(chk ../tools/ko_emu) || { echo "check_fncache_objkey_1825: FAIL: $o"; exit 1; }
if [ "$1" = "--mutate" ]; then
	n=0; k=0
	for m in 'oracle_fncache.py|s/            d = hashlib.sha1(data\[sh\]\[lo:lo + n\])/            d = hashlib.sha1(b"")/' \
		"oracle_auto.py|s/keys\[fn\] + extra + objd.get(fn, 'absent')/keys[fn] + extra/" \
		'oracle_auto.py|/    hs.update(ko_emu.HARNESS_VERSION.encode())/d' \
		'oracle_auto.py|s/fkeys = fn_keys(a, src, allrows, obj)/fkeys = fn_keys(a, src, allrows)/'; do
		f=${m%%|*}; s=${m#*|}; n=$((n + 1)); rm -rf "$D/t"; cp -r ../tools/ko_emu "$D/t"
		sed "$s" "../tools/ko_emu/$f" > "$D/t/$f"
		cmp -s "../tools/ko_emu/$f" "$D/t/$f" && { echo "check_fncache_objkey_1825: FAIL mutant $n did not apply"; exit 1; }
		if chk "$D/t" > /dev/null 2>&1; then echo "mutant $n ($f): SURVIVED"; else k=$((k + 1)); fi
	done
	echo "check_fncache_objkey_1825: mutants $k/$n killed"
	[ $k = $n ] || { echo "check_fncache_objkey_1825: FAIL"; exit 1; }
fi
echo "check_fncache_objkey_1825: ok"
