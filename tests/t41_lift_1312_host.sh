#!/bin/sh
# Host test of the #1312 T41 lift fixes: pm_suspend family, blc/awb/ae api tables, ae_set_at_list, api_ae_set_weight.
# The functions are cut out of tx_isp_t41_recovered.c and compared with a model of the vendor tx-isp-t41.ko loops.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${T41_SRC:-$HERE/../driver/t41/tx_isp_t41_recovered.c}
W=$(mktemp -d); trap 'rm -rf $W' EXIT
python3 - "$SRC" "$W/t41_1312_fn.inc" "$HERE/../driver/include/tx_isp/tx_isp_lift_hint.h" <<'PY'
import re, sys
src = open(sys.argv[1], errors="replace").read().split("\n")
out = ["#include <stdint.h>", '#include "%s"' % sys.argv[3]]
fns = ["tisp_%s_pm_suspend" % k for k in ("ydns", "ae", "af", "bcsh", "clm", "gsm")] + [
    "tisp_blc_api_get", "tisp_awb_get_converge_step", "tisp_ae_get_at_list", "tisp_ae_set_at_list", "api_ae_set_weight"]
for i, l in enumerate(src):   # helper(s) in front of the first pm_suspend
    if l.startswith("static inline __attribute__((always_inline)) void t41_pm_dump_regs("):
        j = i
        while src[j] != "}":
            j += 1
        out += src[i:j + 1] + [""]
for fn in fns:
    idx = [i for i, l in enumerate(src) if re.match(r"^[A-Za-z_][\w \*]*?[ \*]" + fn + r"\([^;]*\)\s*$", l) and src[i + 1] == "{"]
    assert len(idx) == 1, fn
    i = idx[0]
    j = i
    while src[j] != "}":
        j += 1
    out += src[i:j + 1] + [""]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
cc -std=gnu11 -O1 -w -fpermissive -I"$W" -o "$W/t" "$HERE/t41_lift_1312_host.c"
"$W/t"
