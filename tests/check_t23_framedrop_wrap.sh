#!/bin/sh
# check_t23_framedrop_wrap.sh [driver/t23]   (Lu-Fi/open-tx-isp#5)
# The direct-mode frame-start ISR wraps the frame-drop counter (+478) only when it passed
# the period (+477) + 1, like the vendor; the beqzl delay slot must not store 0 always.
d=${1:-$(dirname "$0")/../driver/t23}
f=$d/tx_isp_t23_core.c
[ -f "$f" ] || { echo "usage: $0 [driver/t23]" >&2; exit 2; }
# openimp #1173: the ISR is a readable lift now (oracle-proven, tests/t23_vfp_oracle): the wrap store is the
# statement guarded by the "position < period + 1" test.
awk '/^int32_t ispcore_interrupt_service_routine\(uintptr_t sd\)/{p=1} p&&/if \(!\(\(int32_t\)FC8\(core, 0x1de\) < \(int32_t\)FC8\(core, 0x1dd\) \+ 1\)\)/{w=NR} p&&w&&NR==w+1&&/FC8\(core, 0x1de\) = 0;/{ok=1} p&&/^}/{p=0} END{exit !ok}' "$f" || { echo "check_t23_framedrop_wrap: counter store not conditional (open-tx-isp#5)"; exit 1; }
echo "check_t23_framedrop_wrap: ok"
