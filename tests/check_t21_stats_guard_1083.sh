#!/bin/sh
# check_t21_stats_guard_1083.sh [--mutate]: openimp #1083, stats_guard=1 of the T21 module. The real header runs on the
# host: a write of one word past or in front of a statistics buffer must be reported with its value, a write inside must not.
H=$(cd "$(dirname "$0")" && pwd)
D=$H/../driver/t21
run() { # $1 = directory with the header and the driver source
	t=$(mktemp -d) || return 1
	cat > "$t/h.c" <<'C'
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
static char msg[512];
#define pr_err(...) snprintf(msg, sizeof(msg), __VA_ARGS__)
#include "tx_isp_t21_stats_guard.h"
static const uint32_t size[5] = { 0x6000, 0x4000, 0x2000, 0x4000, 0x4000 };
#define T(c) do { if (!(c)) { printf("check_t21_stats_guard_1083: line %d: %s (msg: %s)\n", __LINE__, #c, msg); return 1; } } while (0)
int main(void)
{
	unsigned int b, i;
	uint32_t *m[5];

	for (b = 0; b < 5; b++) {
		m[b] = calloc(1, size[b] + 0x2000);
		t21_sg_arm(b, m[b], size[b]);
	}
	for (b = 0; b < 5; b++) {
		uint32_t *buf = m[b] + 0x400, n = size[b] / 4, h = t21_sg_hits;

		for (i = 0; i < n; i++) buf[i] = 0xfffffffe;	/* the engine fills its buffer completely */
		t21_sg_check(0, "irq"); t21_sg_check(1, "work");
		T(t21_sg_hits == h);
		buf[n] = 0xfffffffe;				/* one word past the last slot */
		t21_sg_check(0, "irq");
		T(t21_sg_hits == h + 1 && strstr(msg, "behind") && strstr(msg, "= fffffffe") && msg[strlen("tx-isp-t21: STATS GUARD hit buf")] == '1' + (int)b);
		t21_sg_check(1, "work");
		T(t21_sg_hits == h + 1 && buf[n] == 0x5a6b0000);	/* armed again */
		buf[-1] = 0;
		t21_sg_check(0, "irq");
		T(t21_sg_hits == h + 2 && strstr(msg, "in front"));
		buf[n + 0x3ff] = 1;				/* far end: only the full check */
		t21_sg_check(0, "irq"); T(t21_sg_hits == h + 2);
		t21_sg_check(1, "work"); T(t21_sg_hits == h + 3 && strstr(msg, "offset 0xffc"));
		buf[-0x400] = 1;
		t21_sg_check(1, "work"); T(t21_sg_hits == h + 4);
	}
	return 0;
}
C
	${CC:-cc} -O1 -Wall -Wno-format -I"$1" -o "$t/h" "$t/h.c" 2>"$t/err" && timeout 60 "$t/h"
	rc=$?; [ -s "$t/err" ] && head -5 "$t/err"; rm -rf "$t"; [ $rc = 0 ] || return 1
	python3 - "$1/tx_isp_t21_recovered.c" <<'P'
import sys
s = open(sys.argv[1], encoding='latin-1').read(); bad = 0
for x in ('static bool t21_stats_guard;\n', '\tt21_sg_run(0, "hist irq");\n', '\tt21_sg_run(1, "work");\n\tschedule_delayed_work(&t21_sg_work, HZ);\n',
          'alloc_pages_exact(size + 2 * T21_SG_PAGE,', 'return mem + T21_SG_PAGE;', 't21_tisp_stats_size[i] + 2 * T21_SG_PAGE);',
          '\t\tcancel_delayed_work_sync(&t21_sg_work);\n'):
    if s.count(x) != 1: print('check_t21_stats_guard_1083: missing: ' + x.strip()); bad = 1
sys.exit(bad)
P
}
run "$D" || { echo "check_t21_stats_guard_1083: FAIL"; exit 1; }
if [ "${1:-}" = --mutate ]; then
	n=0
	while IFS='|' read -r f e; do
		m=$(mktemp -d); cp "$D/tx_isp_t21_stats_guard.h" "$D/tx_isp_t21_recovered.c" "$m/"
		sed -i "$e" "$m/$f"
		cmp -s "$m/$f" "$D/$f" && { echo "mutant did not apply: $e"; exit 1; }
		run "$m" >/dev/null 2>&1 && { echo "check_t21_stats_guard_1083: mutant survived: $e"; exit 1; }
		rm -rf "$m"; n=$((n + 1))
	done <<'M'
tx_isp_t21_stats_guard.h|s/g->buf + g->size \/ 4 :/g->buf + g->size \/ 4 + 1 :/
tx_isp_t21_stats_guard.h|s/if (!n)$/if (n < 2)/
tx_isp_t21_stats_guard.h|s/: T21_SG_NEAR, who/: 0, who/
tx_isp_t21_stats_guard.h|s/full ? 0 : T21_SG_WORDS - T21_SG_NEAR/T21_SG_WORDS - T21_SG_NEAR/
tx_isp_t21_stats_guard.h|s/^\tt21_sg_fill(g, behind);/\t;/
tx_isp_t21_recovered.c|s/t21_sg_run(0, "hist irq");/;/
M
	echo "check_t21_stats_guard_1083: $n mutants killed"
fi
echo "check_t21_stats_guard_1083: ok"
