#!/bin/sh
# check_t32_ldc_guards.sh [driver/t32]   (Lu-Fi/openimp#978, beyond vendor, approved by the user 2026-11-29)
# 1. host test of tx_isp_t32_ldcguard.h (blocks with 0 size, 3-timeout gate)
# 2. source guard on t32_ldc_ioctl (T32 branch): the gate is checked after the mutex and before any write,
#    a failed copy returns without a wait (no goto wait / no stale completion), a zero block is refused before
#    the first ldc_wr, a done timeout / done is accounted, open resets the counter, reinit_completion
#    precedes the start write.
# 3. mutants: every guard removed must be caught.
d=${1:-$(dirname "$0")/../driver/t32}
here=$(dirname "$0")
[ -f "$d/tx_isp_t32_snapldc.c" ] || { echo "usage: $0 [driver/t32]" >&2; exit 2; }
tmp=$(mktemp -d) || exit 2
trap 'rm -rf "$tmp"' EXIT

src_guard() { # dir -> 0 ok
	f=$1/tx_isp_t32_snapldc.c
	body=$(awk '/^static long t32_ldc_ioctl\(/{n++} n==2&&!p&&/^static long t32_ldc_ioctl\(/{p=1} p{print} p&&/^}/{exit}' "$f")
	[ -n "$body" ] || { echo "no T32 t32_ldc_ioctl"; return 1; }
	ln() { printf '%s\n' "$body" | grep -n -- "$1" | head -1 | cut -d: -f1; }
	lk=$(ln 'mutex_lock(&ldc_lock);'); ga=$(ln 't32_ldc_gate(ldc_consec_timeouts)')
	cp=$(ln 'copy_from_user(ldc_param + 20'); bk=$(ln 't32_ldc_blk_ok(p)'); w0=$(ln 'ldc_wr(16,')
	ri=$(ln 'reinit_completion(&ldc_done);'); st=$(ln 'ldc_wr(4, 1);'); wt=$(ln 'wait_for_completion_timeout')
	for v in "$lk" "$ga" "$cp" "$bk" "$w0" "$ri" "$st" "$wt"; do [ -n "$v" ] || { echo "missing step"; return 1; }; done
	[ "$lk" -lt "$ga" ] && [ "$ga" -lt "$cp" ] && [ "$cp" -lt "$bk" ] && [ "$bk" -lt "$w0" ] && [ "$w0" -lt "$ri" ] &&
		[ "$ri" -lt "$st" ] && [ "$st" -lt "$wt" ] || { echo "order wrong"; return 1; }
	printf '%s\n' "$body" | grep -q 'goto wait' && { echo "goto wait still present"; return 1; }
	printf '%s\n' "$body" | grep -q '^wait:' && { echo "wait label still present"; return 1; }
	# the failed-copy branch returns -EFAULT before the wait
	printf '%s\n' "$body" | awk '/copy_from_user\(ldc_param \+ 20/{c=1} c&&/return -EFAULT/{f=1} END{exit !f}' || { echo "no -EFAULT on copy failure"; return 1; }
	printf '%s\n' "$body" | grep -q 'return -EINVAL' || { echo "no -EINVAL for zero block"; return 1; }
	printf '%s\n' "$body" | grep -q 't32_ldc_account(ldc_consec_timeouts, 0)' || { echo "timeout not accounted"; return 1; }
	printf '%s\n' "$body" | grep -q 't32_ldc_account(ldc_consec_timeouts, 1)' || { echo "done not accounted"; return 1; }
	awk '/^static int t32_ldc_open\(/{p=1} p&&/ldc_consec_timeouts = 0;/{f=1} p&&/^}/{exit} END{exit !f}' "$f" || { echo "open does not reset the counter"; return 1; }
	return 0
}

host() { # dir
	cc -std=c99 -O1 -Wall -Wextra -Werror -I"$1" -o "$tmp/h" "$here/t32_ldc_guard_host.c" && "$tmp/h"
}

host "$d" || { echo "check_t32_ldc_guards: host test FAIL"; exit 1; }
r=$(src_guard "$d") || { echo "check_t32_ldc_guards: source guard FAIL: $r"; exit 1; }

# mutants (a mutant that passes is a hole in the guard)
bad=0
mut() { # name file sed-expr
	rm -rf "$tmp/m"; mkdir "$tmp/m"; cp "$d"/tx_isp_t32_snapldc.c "$d"/tx_isp_t32_ldcguard.h "$tmp/m/"
	sed -i "$3" "$tmp/m/$2"
	if cmp -s "$d/$2" "$tmp/m/$2"; then echo "mutant $1: sed did not change the file"; bad=1; return; fi
	if host "$tmp/m" >/dev/null 2>&1 && src_guard "$tmp/m" >/dev/null 2>&1; then echo "mutant $1 SURVIVED"; bad=1; fi
}
mut zero-w tx_isp_t32_ldcguard.h 's/w\[3\] && w\[4\]/w[4]/'
mut zero-h tx_isp_t32_ldcguard.h 's/w\[3\] && w\[4\]/w[3]/'
mut zero-stride tx_isp_t32_ldcguard.h 's/ && w\[6\]//'
mut gate-4 tx_isp_t32_ldcguard.h 's/T32_LDC_TIMEOUT_MAX	3/T32_LDC_TIMEOUT_MAX	4/'
mut gate-off tx_isp_t32_ldcguard.h 's/>= T32_LDC_TIMEOUT_MAX ? -ETIMEDOUT : 0/>= T32_LDC_TIMEOUT_MAX ? 0 : 0/'
mut no-reset tx_isp_t32_ldcguard.h 's/return done ? 0 :/return done ? consecutive_timeouts :/'
mut gate-call tx_isp_t32_snapldc.c 's/if ((rc = t32_ldc_gate(ldc_consec_timeouts))) {/if ((rc = 0)) {/'
mut goto-wait tx_isp_t32_snapldc.c 's/return -EFAULT;/goto wait;/'
mut no-einval tx_isp_t32_snapldc.c 's/return -EINVAL;/return 0;/'
mut no-blk tx_isp_t32_snapldc.c 's/if (!t32_ldc_blk_ok(p)) {/if (0) {/'
mut no-count tx_isp_t32_snapldc.c 's/ldc_consec_timeouts = t32_ldc_account(ldc_consec_timeouts, 0);//'
mut no-open-reset tx_isp_t32_snapldc.c 's/^\t\tldc_consec_timeouts = 0;$//'
mut no-reinit tx_isp_t32_snapldc.c '/ldc_wr(112, 0);/{n;s/reinit_completion(&ldc_done);//}'
[ $bad = 0 ] || { echo "check_t32_ldc_guards: mutant check FAIL"; exit 1; }
echo "check_t32_ldc_guards: ok"
