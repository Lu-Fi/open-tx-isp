#!/bin/sh
# check_t33_listskip_1489.sh [driver]   (Lu-Fi/openimp#1489, beyond vendor, user OK 2026-12-15)
# t33_awb_list_gain / t33_dg_list_set run their list only when a word changed (or after an invalidation):
#  - behaviour: the two functions are cut out of tx_isp_t32_hw.c and run against a fake list page;
#  - source: every rebuild / reprogram path drops the cache (mod_done, free, stream-on write_all, bin switch,
#    lib init reset, init, gr_commit / gr_rerun).
# Without an argument it mutates copies of the sources: every mutation must be reported.
d=${1:-$(dirname "$0")/../driver}
f=$d/t32/tx_isp_t32_hw.c
[ -f "$f" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
CC=${HOSTCC:-cc}
fbody() { awk -v F="$2" '$0 ~ "^[a-z].*[ *]" F "\\(.*\\)$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
run() {
	D=$1; n=0; F=$D/t32/tx_isp_t32_hw.c; T=$(mktemp -d)
	{
		cat <<'H'
#include <stdio.h>
#include <string.h>
typedef unsigned int u32; typedef unsigned long long u64;
#define T33_MOD_AWBG 7
#define T33_MOD_DG 5
#define T33_RCFG_TRIG 1
#define T33_SW(l, s, x) ((l)[(s) + 1] = (x))
#define local_irq_save(x) ((void)(x))
#define local_irq_restore(x) ((void)(x))
#include <stdbool.h>
static u64 t33_mod_built = ~0ULL; static u32 t33_mod_dirty; static u32 page[1024]; static u32 trig; static int runs;
static u32 *t33_mod_buf(unsigned int id) { (void)id; return page; }
static u32 isp_rd(u32 r) { (void)r; return trig; }
static void isp_wr(u32 r, u32 v) { (void)r; (void)v; runs++; }
static void t33_list_wb(u32 a, u32 b) { (void)a; (void)b; }
static void t33_mod_mark(u32 b) { t33_mod_dirty |= b; runs++; }
H
		awk '/^static struct \{$/ {p=1} p {print} p && /^\} t33_lcache;/ {exit}' "$F"
		fbody "$F" t33_lcache_inval
		fbody "$F" t33_awb_list_gain
		fbody "$F" t33_dg_list_set
		cat <<'M'
#define CHK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); bad++; } } while (0)
int main(void)
{
	int bad = 0;
	runs = 0; t33_awb_list_gain(0x100, 0x200); CHK(runs == 1, "awbg first run");
	runs = 0; t33_awb_list_gain(0x100, 0x200); CHK(runs == 0, "awbg unchanged skipped");
	runs = 0; t33_awb_list_gain(0x101, 0x200); CHK(runs == 1, "awbg r changed");
	runs = 0; t33_awb_list_gain(0x101, 0x201); CHK(runs == 1, "awbg b changed");
	runs = 0; t33_awb_list_gain(0x101, 0x201); CHK(runs == 0, "awbg unchanged again");
	page[4] ^= 1; runs = 0; t33_awb_list_gain(0x101, 0x201); CHK(runs == 1, "awbg list word changed under us");
	runs = 0; t33_lcache_inval(); t33_awb_list_gain(0x101, 0x201); CHK(runs == 1, "awbg after invalidate");
	runs = 0; t33_dg_list_set(0x400); CHK(runs == 1, "dg first run");
	runs = 0; t33_dg_list_set(0x400); CHK(runs == 0, "dg unchanged skipped");
	runs = 0; t33_dg_list_set(0x401); CHK(runs == 1, "dg changed");
	page[2] = 0; runs = 0; t33_dg_list_set(0x401); CHK(runs == 1, "dg slot 1 clobbered");
	runs = 0; t33_dg_list_set(0x401); CHK(runs == 0, "dg unchanged again");
	runs = 0; t33_lcache_inval(); t33_dg_list_set(0x401); CHK(runs == 1, "dg after invalidate");
	return bad;
}
M
	} > $T/t.c
	if ! $CC -w -o $T/t $T/t.c 2> $T/err; then echo "check_t33_listskip: host test does not build"; head -3 $T/err; n=$((n + 1))
	else $T/t > $T/out || { cat $T/out; n=$((n + $(grep -c FAIL $T/out))); }; fi
	rm -rf $T
	for fn in t33_mod_done t33_rcfg_write_all t33_core_bin_switch t33_tisp_init t33_gr_commit t33_gr_rerun; do
		fbody "$F" $fn | grep -q 't33_lcache_inval();' || { echo "check_t33_listskip: $fn does not drop the list cache"; n=$((n + 1)); }
	done
	awk '/t33_mod_built = 0;/ {getline; print}' "$F" | grep -q 't33_lcache_inval();' || { echo "check_t33_listskip: list free does not drop the cache"; n=$((n + 1)); }
	grep -B1 't33_all_reset(&t33_dn);' "$F" | grep -q 't33_lcache_inval();' || { echo "check_t33_listskip: lib init reset does not drop the cache"; n=$((n + 1)); }
	return $n
}
run "$d"; r=$?
[ "$r" -eq 0 ] && echo "check_t33_listskip: OK"
if [ -z "$1" ]; then
	M=$(mktemp -d); k=0; bad=0
	mut() { # mut <sed expr>
		rm -rf $M/d; cp -r "$d" $M/d; sed -i "$1" $M/d/t32/tx_isp_t32_hw.c; k=$((k + 1))
		cmp -s "$d/t32/tx_isp_t32_hw.c" $M/d/t32/tx_isp_t32_hw.c && { echo "mutation $k did not change the source"; bad=1; return; }
		(run $M/d) > $M/o 2>&1 && { echo "mutation $k NOT detected: $1"; bad=1; }
	}
	mut 's/if (t33_lcache.awbg_ok \&\& /if (0 \&\& /'
	mut 's/t33_lcache.awbg_ok \&\& //'
	mut 's/t33_lcache.dg_ok \&\& //'
	mut 's/ \&\& t33_lcache.b == b//; s/ \&\& l\[5\] == b)/)/'
	mut 's/t33_lcache.dg == v \&\& //; s/ \&\& l\[4\] == v \&\& l\[5\] == v//'
	mut 's/ \&\& l\[2\] == 1)/)/'
	mut 's/^\tt33_lcache.awbg_ok = true;//'
	mut '/^static void t33_rcfg_write_all/,/^}/ s/t33_lcache_inval();//'
	mut '/^void t33_core_bin_switch/,/^}/ s/t33_lcache_inval();//'
	mut '/^static void t33_mod_done/,/^}/ s/t33_lcache_inval();//'
	mut '/^static void t33_gr_commit/,/^}/ s/t33_lcache_inval();//'
	mut '/^static void t33_tisp_init(/,/^}/ s/t33_lcache_inval();//'
	rm -rf $M
	[ $bad -eq 0 ] && echo "check_t33_listskip: $k mutations all detected" || r=1
fi
exit $r
