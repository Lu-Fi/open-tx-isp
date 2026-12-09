#!/bin/sh
# Host test of the #1315 T23 lift fixes (param_array get/set offsets) against the vendor tx-isp-t23.ko model.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${T23_SRC:-$HERE/../driver/t23/tx_isp_t23_core.c}
W=$(mktemp -d); trap 'rm -rf $W' EXIT
python3 -I - "$SRC" "$W/t23_1315_fn.inc" "$HERE/t23_lift_1315_model.h" <<'PY'
import re, sys
src = open(sys.argv[1], errors="replace").read().split("\n")
fns = re.findall(r'"(tisp_\w+_param_array_(?:get|set))"', open(sys.argv[3]).read())
out = ["#include <stdint.h>", "#define TX_ISP_HOST_TEST 1"]
for fn in fns:
    idx = []
    for i, l in enumerate(src):   # definition: starts in column 0, "{" alone on a line within 3 lines, no ";" before it
        if re.match(r"^[A-Za-z_][\w \*]*?[ \*]" + fn + r"\(", l):
            k = i
            while k < i + 4 and not src[k].endswith(";") and src[k] != "{":
                k += 1
            if src[k] == "{":
                idx.append(i)
    assert len(idx) == 1, (fn, idx)
    i = idx[0]; j = i
    while src[j] != "}":
        j += 1
    out += src[i:j + 1] + [""]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
cc -std=gnu11 -O1 -w -fpermissive -I"$W" -o "$W/t" "$HERE/t23_lift_1315_host.c"
"$W/t"
# isp_vic_frd_show (ko 0xe34): $LC21 " %d, %d\n", $LC22 = 13 x "%d", $LC23 on the error path (text guard)
python3 -I - "$SRC" <<'PY'
import re, sys
s = open(sys.argv[1], errors="replace").read()
i = s.index("static int isp_vic_frd_show(struct seq_file *seq, void *v)\n{")
b = s[i:s.index("\n}\n", i)]
assert 'private_seq_printf(sv2, " %d, %d\\n", direction, result);' in b, "frd_show line 1"
m = re.search(r'private_seq_printf\(sv2, "((?:%d, ){12}%d)\\n"((?:, sv0\[\d+\]){13})\);', b)
assert m, "frd_show line 2"
assert re.findall(r"sv0\[(\d+)\]", m.group(2)) == [str(k) for k in range(13)], "frd_show args"
assert 'isp_printf(2, "The parameter is invalid!\\n"' in b, "frd_show error path"
print("PASS: isp_vic_frd_show formats")
PY
