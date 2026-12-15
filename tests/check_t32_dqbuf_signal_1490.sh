#!/bin/sh
# check_t32_dqbuf_signal_1490.sh [--mutate] [driver/t32]   (Lu-Fi/openimp#1490, beyond vendor, user OK 2026-12-15, T32+T33)
# The DQBUF wait loop must not wait again on -512 (-ERESTARTSYS); it returns the result.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t32}
[ -f "$d/tx_isp_t32_fch_dq.h" ] || { echo "usage: $0 [--mutate] [driver/t32]" >&2; exit 2; }
F=check_t32_dqbuf_signal_1490
run() {
	fail=0
	l=$(grep -n 'os->wait(ch + T32_DQ_WAITQ' "$1/tx_isp_t32_fch_dq.h" | head -1 | cut -d: -f1)
	[ -n "$l" ] || { echo "$F: wait call not found"; return 1; }
	b=$(sed -n "$((l+1)),$((l+8))p" "$1/tx_isp_t32_fch_dq.h")
	echo "$b" | grep -q -- '-512' && { echo "$F: -512 still retried"; fail=1; }
	echo "$b" | grep -q 'if (ret == 0)' || { echo "$F: only ret == 0 may continue"; fail=1; }
	echo "$b" | grep -q 'return ret;' || { echo "$F: result not returned"; fail=1; }
	echo "$b" | grep -q 'ret != 0\|ret > 0\|ret < 0' && { echo "$F: unexpected condition"; fail=1; }
	return $fail
}
if [ $mut -eq 0 ]; then
	run "$d" && echo "$F: OK"; exit $?
fi
run "$d" || { echo "$F: base already fails"; exit 1; }
t=$(mktemp -d) || exit 2; trap 'rm -rf "$t"' EXIT; bad=0
m() {
	rm -rf "$t/d"; mkdir "$t/d"; cp "$d"/tx_isp_t32_fch_dq.h "$t/d/"; sed -i "$2" "$t/d/tx_isp_t32_fch_dq.h"
	if run "$t/d" >/dev/null 2>&1; then echo "$F: mutation '$1' NOT caught"; bad=1; else echo "$F: mutation '$1' caught"; fi
}
m 'retry -512 again' 's/if (ret == 0)$/if (ret == 0 || ret == -512)/'
m 'drop return' 's/return ret;\t\/\* vendor/return 0;\t\/* vendor/'
m 'retry on any' 's/if (ret == 0)$/if (ret != 0)/'
m 'no continue on 0' 's/if (ret == 0)$/if (ret == 1)/'
exit $bad
