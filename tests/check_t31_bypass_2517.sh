#!/bin/sh
# check_t31_bypass_2517.sh [--mutate] [driver/t31]   (Lu-Fi/openimp #2517, #2494)
# T31 tuning set controls 0x8000161..0x8000169: the real switch arms run on the host.
# 0x8000164 (SetISPProcess / SetISPBypass) may set the bypass flag only with isp_bypass_graph=1: the flag makes the core
# interrupt handler return early and QBUF drop the buffers, which stops a running stream until reboot.
# 0x8000165, 0x8000167, 0x8000168 answer 0 without an effect (vendor ko 0x63d0..0x63f4).
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
C=$d/tx_isp_tuning.c; B=$d/tx_isp_t31_bypass.h
[ -f "$C" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
cat > "$T/h.c" <<'EOF'
#include <stdbool.h>
#include <stdio.h>
#define pr_info(...) do { } while (0)
#define pr_warn_ratelimited(...) (warned++)
struct ctrl { int value; };
static struct { bool bypass_enabled; } dev, *ourISPdev = &dev;
static int warned, graph;
int tx_isp_bypass_graph_on(void) { return graph; }
#include "bypass.h"
static int s_ctrl(unsigned int cmd, struct ctrl *ctrl)
{
	int ret = 0;

	switch (cmd) {
#include "cut.h"
	default: ret = -1;
	}
	return ret;
}
int main(void)
{
	static const int v[] = { 0, 1, 2, -1, 0x7fff1234, 1 };
	unsigned int i, id, bad = 0;

	for (graph = 0; graph < 2; graph++)
		for (i = 0; i < sizeof(v) / sizeof(v[0]); i++) {
			struct ctrl c = { v[i] };
			int want = graph && v[i] != 1, r;

			warned = 0;
			r = s_ctrl(0x8000164, &c);
			if (r || dev.bypass_enabled != want || warned != (!graph && v[i] != 1)) {
				printf("FAIL graph %d value %d: ret %d bypass %d warned %d\n", graph, v[i], r, dev.bypass_enabled, warned);
				bad++;
			}
		}
	for (id = 0x8000161; id <= 0x8000168; id++) {
		struct ctrl c = { 1 };

		if (id == 0x8000162 || id == 0x8000164 || id == 0x8000166)
			continue; /* own arms */
		if (s_ctrl(id, &c)) {
			printf("FAIL control 0x%x refused\n", id);
			bad++;
		}
	}
	if (!bad)
		printf("PASS t31 bypass and freeze controls\n");
	return bad != 0;
}
EOF
run() { # tuning.c bypass.h tag
	n1=$(grep -n '^static int apical_isp_core_ops_s_ctrl(\|^int apical_isp_core_ops_s_ctrl(' "$1" | tail -1 | cut -d: -f1)
	{
		awk -v s="${n1:-0}" 'NR < s {next} /^        case 0x8000164:/ {p = 1} /^        case 0x980918:/ {if (p) exit} p {print}' "$1"
		awk -v s="${n1:-0}" 'NR < s {next} /^        case 0x8000161:/ {p = 1} p {print} p && /break;/ {exit}' "$1"
	} > "$T/cut.h"
	grep -q 'bypass_enabled = ' "$T/cut.h" && grep -q 0x8000161 "$T/cut.h" || { echo "FAIL: control arms not found"; return 3; }
	if [ -f "$2" ]; then cp "$2" "$T/bypass.h"; else : > "$T/bypass.h"; fi
	${HOSTCC:-gcc} -O1 -Wall -Wno-unused -I"$T" -o "$T/$3" "$T/h.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	"$T/$3"
}
run "$C" "$B" real || exit 1
grep -A2 '^int tx_isp_bypass_graph_on(void)' "$d/tx_isp_module.c" | grep -q 'return isp_bypass_graph != 0;' || { echo "FAIL: module parameter not used"; exit 1; }
[ $mut = 1 ] || exit 0
n=0; bad=0
m() { # file(c|b) sed-expression
	n=$((n + 1)); cp "$C" "$T/m.c"; cp "$B" "$T/m.h"
	if [ "$1" = c ]; then f=$T/m.c; o=$C; else f=$T/m.h; o=$B; fi
	sed -i "$2" "$f"
	cmp -s "$f" "$o" && { echo "mutant $n not applied: $2"; bad=1; return; }
	run "$T/m.c" "$T/m.h" "m$n" > "$T/out"; r=$?
	[ $r = 1 ] || { echo "mutant $n (rc $r) not killed: $2"; bad=1; }
}
m b 's/value != 1 && graph/value != 1/'
m b 's/value != 1 && graph/graph/'
m b 's/value != 1 && graph/!value \&\& graph/'
m c 's/t31_bypass_request(ctrl->value, 1))/bypass)/'
m c '/^        case 0x8000165:/d'
m c '/^        case 0x8000167:/d'
m c '/^        case 0x8000168:/d'
[ $bad = 0 ] && echo "PASS $n mutants killed"
exit $bad
