#!/bin/sh
# openimp #1322: the AWB reference point pass (t32_awb_ct_detect_refs, driver/t32/tx_isp_t32_awbdet.h) works zone by zone;
# host run against the point by point form (t32_awbrefs/refs_host.c), then mutations: every one must be detected.
# The vendor proof is tests/t32_oracle/t32_awbd*_oracle (needs the reference C).
H=$(cd "$(dirname "$0")" && pwd)
D=$H/../driver/t32
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
build() {	# $1 = driver dir, $2 = output
	${HOSTCC:-cc} -O1 -fno-pie -w -I"$H/t32_oracle" -I"$1" "$H/t32_awbrefs/refs_host.c" "$H/t32_oracle/env.c" -no-pie -o "$2"
}
build "$D" "$T/ok" && "$T/ok" || exit 1
cp -r "$D" "$T/d"
n=0; miss=0
while IFS= read -r e; do
	n=$((n + 1))
	sed "$e" "$D/tx_isp_t32_awbdet.h" > "$T/d/tx_isp_t32_awbdet.h"
	cmp -s "$T/d/tx_isp_t32_awbdet.h" "$D/tx_isp_t32_awbdet.h" && { echo "t32_awbrefs: mutation $n did not apply: $e"; miss=$((miss + 1)); continue; }
	build "$T/d" "$T/m" 2>/dev/null || { echo "t32_awbrefs: mutation $n does not build: $e"; miss=$((miss + 1)); continue; }
	timeout 60 "$T/m" >/dev/null 2>&1 && { echo "t32_awbrefs: mutation $n NOT detected: $e"; miss=$((miss + 1)); }
done <<'MUT'
s/if (dist >= 818) {/if (dist >= 700) {/
s/if (set \&\& far < v)/if (far < v)/
s/u32 far = 256U << os;/u32 far = 255U << os;/
s/w = (set ? 256 - w : w) << os;/w = (set ? 255 - w : w) << os;/
s/if (set ? w < v : v < w)/if (w < v)/
s/dist = dr \* dr + db \* db, w;/dist = dr * dr + dr * db, w;/
s/for (i = 0; i < n\[set\]; i++, p += 2) {/for (i = 1; i < n[set]; i++, p += 2) {/
MUT
echo "t32_awbrefs: $n mutations, $miss not detected"
[ "$miss" = 0 ]
