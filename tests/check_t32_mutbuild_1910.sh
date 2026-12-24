#!/bin/sh
# check_t32_mutbuild_1910.sh [tests dir] [driver/t32]   (Lu-Fi/openimp#1910)
# Cheap part of check_t32_mutbuild.sh for make check: the two confs that had a mutation which applied but no
# longer built (fp -> fp_bits rename in tx_isp_t32_awbdet.h) and the GIB / AE confs of the same issue must
# build, and the check itself must fail on such a mutation (a copy of the awbe conf with the old line).
t=${1:-$(dirname "$0")}
d=${2:-$t/../driver/t32}
t=$(cd "$t" && pwd) || exit 2
d=$(cd "$d" && pwd) || exit 2
tmp=$(mktemp -d) || exit 2
trap 'rm -rf "$tmp"' EXIT
sh "$t/check_t32_mutbuild.sh" "$t" "$d" t32_awbu_oracle t32_awbe_oracle t32_gibx_oracle t32_aev3_oracle > "$tmp/pos" 2>&1 ||
	{ cat "$tmp/pos"; echo "t32_mutbuild_1910_check: FAIL (a mutation of the four confs does not build)"; exit 1; }
# negative: the same conf with one replacement naming an undeclared variable
mkdir "$tmp/t32_oracle"
for f in "$t"/t32_oracle/*.h "$t"/t32_oracle/*.inc "$t"/t32_oracle/t32_awbe_oracle.c; do ln -s "$f" "$tmp/t32_oracle/"; done
sed 's/d->mr = t32_awb_fixdiv(fp_bits, d->sr, d->sw);\/$/d->mr = t32_awb_fixdiv(no_such_var, d->sr, d->sw);\//' \
	"$t/t32_oracle/t32_awbe_oracle.conf" > "$tmp/t32_oracle/t32_awbe_oracle.conf"
cmp -s "$tmp/t32_oracle/t32_awbe_oracle.conf" "$t/t32_oracle/t32_awbe_oracle.conf" &&
	{ echo "t32_mutbuild_1910_check: FAIL (the negative case no longer applies to t32_awbe_oracle.conf)"; exit 1; }
if sh "$t/check_t32_mutbuild.sh" "$tmp" "$d" t32_awbe_oracle > "$tmp/neg" 2>&1; then
	cat "$tmp/neg"; echo "t32_mutbuild_1910_check: FAIL (a mutation with an undeclared variable passed)"; exit 1
fi
[ "$(grep -c '^NOBUILD t32_awbe_oracle.conf #1:' "$tmp/neg")" = 1 ] && [ "$(grep -c '^NOBUILD' "$tmp/neg")" = 1 ] ||
	{ cat "$tmp/neg"; echo "t32_mutbuild_1910_check: FAIL (expected exactly NOBUILD #1 in the negative case)"; exit 1; }
echo "t32_mutbuild_1910_check: PASS ($(sed -n 's/^t32_mutbuild_check: PASS (\(.*\))$/\1/p' "$tmp/pos"); the undeclared-variable case fails)"
