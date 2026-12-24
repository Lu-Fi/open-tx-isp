#!/bin/sh
# check_t32_oracle_refinput_1912.sh (openimp #1912): the t32_oracle runner takes its reference C from T32_ORACLE_REF
# (read-only copy of PR #15 outside the tree, set by the oracle env) when tests/t32_oracle/ref is absent.
# Without it: SKIP with the reason; with it: t32_ccmx_oracle and t32_aeb_oracle (includes ref/ from its source) run.
H=$(cd "$(dirname "$0")" && pwd); R=$H/t32_oracle/run.sh; o=$(mktemp -d); trap 'rm -rf "$o"' EXIT
[ -d "$H/t32_oracle/ref" ] && { echo "check_t32_oracle_refinput_1912: SKIP (tests/t32_oracle/ref present: in-tree reference wins)"; exit 0; }
x=$(env -u T32_ORACLE_REF T32O_OUT=$o/a T40_ORACLE_STRICT=0 sh "$R" t32_ccmx_oracle 2>&1); rc=$?
[ $rc = 0 ] && echo "$x" | grep -q 'SKIP (reference C not in next.*T32_ORACLE_REF' || { echo "check_t32_oracle_refinput_1912: FAIL no SKIP reason without T32_ORACLE_REF (rc $rc): $x"; exit 1; }
[ -n "$T32_ORACLE_REF" ] || { echo "check_t32_oracle_refinput_1912: SKIP (T32_ORACLE_REF not set: run with tools/oracle_env.sh)"; exit 0; }
for n in t32_ccmx_oracle t32_aeb_oracle; do
	y=$(T32O_OUT=$o/b sh "$R" $n 2>&1); rc=$?
	[ $rc = 0 ] && echo "$y" | grep -q "^$n: PASS" && ! echo "$y" | grep -q SKIP || { echo "check_t32_oracle_refinput_1912: FAIL $n with T32_ORACLE_REF (rc $rc): $(echo "$y" | tail -2)"; exit 1; }
done
echo "check_t32_oracle_refinput_1912: ok (SKIP without the reference, 2 oracles PASS with T32_ORACLE_REF)"
