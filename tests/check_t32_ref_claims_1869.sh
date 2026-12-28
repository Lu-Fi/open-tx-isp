#!/bin/sh
# check_t32_ref_claims_1869.sh [repo root]   (Lu-Fi/openimp#1869)
# Reference module of the T32 oracles = 3de22982 ("SDK firmware", newer vendor build); the camera's own module is 71bfc866
# ("stock of the camera"). 945 functions are identical in both (t32_ref/ident_945.txt). A T32 test or document may say
# "shipped" / "stock of the camera" for a function only if it is on that list or has its own proof on 71bfc866
# (t32_ref/stock_proven.txt). Checked: every claim line of the T32 texts, every vendor function name on it.
# Own variable names T32RC_*, nothing general is read from the environment.
T32RC_ROOT=${1:-$(cd "$(dirname "$0")/.." && pwd)}
T32RC_LIST=$T32RC_ROOT/tests/t32_ref/ident_945.txt
T32RC_PROV=$T32RC_ROOT/tests/t32_ref/stock_proven.txt
[ -r "$T32RC_LIST" ] && [ -r "$T32RC_PROV" ] || { echo "t32_ref_claims_1869_check: FAIL lists missing"; exit 1; }
t32rc_scan() {
	python3 - "$T32RC_ROOT" "$T32RC_LIST" "$T32RC_PROV" <<'PY'
import glob, os, re, sys
root, lst, prov = sys.argv[1:4]
def names(p):
    return {l.split("\t")[0].strip() for l in open(p) if l.strip() and not l.startswith("#")}
ok = names(lst) | names(prov)
t = root + "/tests/"
files = set(glob.glob(t + "*t32*") + glob.glob(t + "t32_oracle/*") + glob.glob(t + "t33_binoracle/t32-*")
            + glob.glob(root + "/driver/t32/README.md") + glob.glob(root + "/docs/*T32*"))
mixed = [t + "README.oracles.md", t + "Makefile"]    # other SoCs too: only lines that name T32
claim = re.compile(r"\bshipped\b|stock of the camera|same as the shipped", re.I)
func = re.compile(r"\b(?:tisp_\w+|ispcore_\w+|lib_tisp_\w+|isp_\w+|vic_\w+|tx_isp_(?!t3)\w+|Tiziano_\w+)\b")
n = bad = 0
for p in sorted(files) + mixed:
    if not os.path.isfile(p) or p.endswith(("ident_945.txt", "stock_proven.txt", "check_t32_ref_claims_1869.sh")):
        continue
    for i, l in enumerate(open(p, errors="replace").read().split("\n")):
        if not claim.search(l) or (p in mixed and not re.search(r"t32", l, re.I)):
            continue
        n += 1
        for f in sorted(set(func.findall(l))):
            if f not in ok:
                bad += 1
                print("BADCLAIM %s:%d: %s is not identical in 3de22982 and 71bfc866 (t32_ref/ident_945.txt) and has no stock proof" % (os.path.relpath(p, root), i + 1, f))
print("N %d %d" % (n, bad))
PY
}
out=$(t32rc_scan) || { echo "t32_ref_claims_1869_check: FAIL scan error"; exit 1; }
echo "$out" | grep '^BADCLAIM' && T32RC_BAD=1
T32RC_N=$(echo "$out" | sed -n 's/^N \([0-9]*\) .*/\1/p')
T32RC_IDN=$(grep -vc '^#' "$T32RC_LIST")
[ "$T32RC_IDN" = 945 ] || { echo "t32_ref_claims_1869_check: FAIL list has $T32RC_IDN names, not 945"; exit 1; }
[ "${T32RC_N:-0}" -ge "${T32RC_MIN:-3}" ] || { echo "t32_ref_claims_1869_check: FAIL only ${T32RC_N:-0} claim lines found (pattern rot?)"; exit 1; }
[ -z "$T32RC_BAD" ] || { echo "t32_ref_claims_1869_check: FAIL"; exit 1; }
[ -n "$T32RC_NOSELF" ] && { echo "t32_ref_claims_1869_check: PASS ($T32RC_N claim lines)"; exit 0; }
# mutants on a copy of the texts: each must turn the check red
T32RC_TMP=$(mktemp -d) || exit 2
trap 'rm -rf "$T32RC_TMP"' EXIT
T32RC_K=0
t32rc_mut() {	# <label> <file> <sed expr> [<file2> <sed expr2>]
	rm -rf "$T32RC_TMP/r"; mkdir -p "$T32RC_TMP/r/tests/t32_ref" "$T32RC_TMP/r/tests/t33_binoracle" "$T32RC_TMP/r/driver/t32"
	cp "$T32RC_LIST" "$T32RC_PROV" "$T32RC_TMP/r/tests/t32_ref/"
	cp "$T32RC_ROOT"/tests/t33_binoracle/t32-clmcsc.c "$T32RC_ROOT"/tests/t33_binoracle/t32-clmcsc71.conf "$T32RC_TMP/r/tests/t33_binoracle/"
	cp "$T32RC_ROOT"/tests/README.oracles.md "$T32RC_TMP/r/tests/"
	sed -i "$3" "$T32RC_TMP/r/$2"; [ -z "$4" ] || sed -i "$5" "$T32RC_TMP/r/$4"
	if T32RC_NOSELF=1 T32RC_MIN=1 sh "$0" "$T32RC_TMP/r" >/dev/null 2>&1; then echo "t32_ref_claims_1869_check: mutant survived: $1"; exit 1; fi
	T32RC_K=$((T32RC_K + 1))
}
# the unmutated copy must pass (the copy is complete enough for the claims it keeps)
rm -rf "$T32RC_TMP/r"; mkdir -p "$T32RC_TMP/r/tests/t32_ref" "$T32RC_TMP/r/tests/t33_binoracle"
cp "$T32RC_LIST" "$T32RC_PROV" "$T32RC_TMP/r/tests/t32_ref/"; cp "$T32RC_ROOT"/tests/t33_binoracle/t32-clmcsc.c "$T32RC_TMP/r/tests/t33_binoracle/"
T32RC_NOSELF=1 T32RC_MIN=1 sh "$0" "$T32RC_TMP/r" >/dev/null 2>&1 || { echo "t32_ref_claims_1869_check: FAIL the unmutated copy is refused"; exit 1; }
t32rc_mut "proof list emptied" tests/t32_ref/stock_proven.txt '/^tisp_csc_api_get/d'
t32rc_mut "claim on a differing function" tests/t33_binoracle/t32-clmcsc.c '/^ \* tisp_csc_api_get of the stock/s/tisp_csc_api_get/tisp_ae_get_bv/'
t32rc_mut "claim on a differing function (second place)" tests/t33_binoracle/t32-clmcsc.c '/^\/\* the stock of the camera (block/s/(block/tisp_ae_get_bv (block/'
# control: a claim on an identical function is fine; the same claim after the name left the list is not
t32rc_mut "identical function dropped from the list" tests/t33_binoracle/t32-clmcsc.c '$a /* same as the shipped module: tisp_ae_algorithm */' tests/t32_ref/ident_945.txt '/^tisp_ae_algorithm$/d'
rm -rf "$T32RC_TMP/r"; mkdir -p "$T32RC_TMP/r/tests/t32_ref" "$T32RC_TMP/r/tests/t33_binoracle"
cp "$T32RC_LIST" "$T32RC_PROV" "$T32RC_TMP/r/tests/t32_ref/"; cp "$T32RC_ROOT"/tests/t33_binoracle/t32-clmcsc.c "$T32RC_TMP/r/tests/t33_binoracle/"
echo '/* same as the shipped module: tisp_ae_algorithm */' >> "$T32RC_TMP/r/tests/t33_binoracle/t32-clmcsc.c"
T32RC_NOSELF=1 T32RC_MIN=1 sh "$0" "$T32RC_TMP/r" >/dev/null 2>&1 || { echo "t32_ref_claims_1869_check: FAIL a claim on an identical function is refused"; exit 1; }
echo "t32_ref_claims_1869_check: PASS ($T32RC_N claim lines, $T32RC_K/$T32RC_K mutants found)"
