#!/bin/sh
# check_ho1224_t32_list.sh [driver] [--mutate]   (Lu-Fi/openimp#1820, hand oracle 2026-12-24)
# T33 register-list glue of driver/t32/tx_isp_t32_hw.c: t33_lcache_inval, t33_mod_buf, t33_list_wb, t33_mod_done,
# t33_rcfg_write_all.  Our own functions (tools/ko_emu/t3x_alias.tsv NOVENDOR), so the reference is the model in
# ho1224_t32_list_host.c: the five bodies are cut out of the driver source and run on random and edge states, once
# as the T32 module builds them and once as the T33 module does (-DTX_ISP_T33): list page lookup / first-use
# allocation, cache write-back of exactly the started lists (#1492), AWBG / DG cache dropped by every rebuild
# (#1489), list table words, start words 0x22010 / 0x22014, the bounded wait (T32 1000 x 1 us, T33 1001 x 5 ms with
# 0x22028 / 0x2202c cleared, SDK 2.1.0 lib_tisp_stream_on, #927) and the first-frame flags.
# --mutate: the unchanged source must pass first, then every source mutation must fail the run.
here=$(cd "$(dirname "$0")" && pwd)
mutate=0
[ "$1" = --mutate ] && { mutate=1; shift; }
d=${1:-$here/../driver}
[ "$2" = --mutate ] && mutate=1
CC=${CC:-cc}
N=check_ho1224_t32_list
F=t32/tx_isp_t32_hw.c
HDRS="tx_isp_t32_rcfg.h tx_isp_t32_rcfg33.h tx_isp_t32_regs.h tx_isp_t33_lsf.h tx_isp_t33_tmoA.h"
[ -f "$d/$F" ] || { echo "usage: $0 [driver] [--mutate]" >&2; exit 2; }
fbody() { awk -v F="$2" '$0 ~ "^[a-z].*[ *]" F "\\(.*\\)$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
run() {		# run <driver dir> <rounds>: 0 = the model agrees in both variants, 3 = no build
	D=$1; t=$(mktemp -d) || return 2
	{ for h in $HDRS; do cat "$D/t32/$h"; done; grep -E '^#define (T33_INIT_REFRESH|T33_TMO_LIST_ORDER)[[:space:]]' "$D/$F"; } |
		grep -E '^#define (T33_MODULES|T32_RCFG_TABLE_WORDS|T33_RCFG_TRIG|T33_RCFG_TRIG_HI|T33_RCFG_CLR28|T32_RDMA_IRQ_CLR|T33_MOD_TOP|T33_MOD_AWB|T33_MOD_LSF|T33_TMOA_FLAG|T33_TMO_LIST_WORDS|T33_INIT_REFRESH|T33_TMO_LIST_ORDER)[[:space:]]' > "$t/defs.h"
	{ awk '/^static struct \{$/{b=1; buf=""} b{buf=buf $0 "\n"} /^\} t33_lcache;$/{printf "%s", buf; exit} /^\}/{b=0}' "$D/$F"
	  sed -n '/^\/\* lists the vendor.s tisp_rcfg_t33_write_all_reg does not start/,/^#endif/p' "$D/$F"; } > "$t/types.h"
	for f in t33_lcache_inval t33_mod_buf t33_list_wb t33_mod_done t33_rcfg_write_all; do
		fbody "$D/$F" $f > "$t/f.c"
		[ -s "$t/f.c" ] || { echo "$N: $f not found in $F"; rm -rf "$t"; return 1; }
		cat "$t/f.c"
	done > "$t/funcs.h"
	rc=0
	for v in "" -DTX_ISP_T33; do
		if $CC -O1 -Wall -Wextra -Wno-unused -Wno-unused-parameter -Wno-sign-compare $v -DHO_DEFS="\"$t/defs.h\"" -DHO_TYPES="\"$t/types.h\"" \
			-DHO_FUNCS="\"$t/funcs.h\"" "$here/ho1224_t32_list_host.c" -o "$t/h" 2> "$t/cc.log"; then
			timeout 300 "$t/h" "$2" > "$t/out" 2>&1 || { rc=1; head -5 "$t/out"; }
		else
			echo "$N: host build failed ($v)"; head -5 "$t/cc.log"; rc=3; break
		fi
	done
	rm -rf "$t"
	return $rc
}
run "$d" 20000 || { echo "$N: FAILED"; exit 1; }
echo "$N: ok (5 functions against the model, T32 and T33 build, 20000 states)"
[ $mutate = 1 ] || exit 0
k=0; n=0
mut() {		# mut <name> <sed script> [file]: the mutated copy must differ from the source and fail the run
	n=$((n + 1)); m=$(mktemp -d); mkdir -p "$m/t32"; mf=${3:-$F}
	for h in $HDRS tx_isp_t32_hw.c; do cp "$d/t32/$h" "$m/t32/"; done
	sed -i "$2" "$m/$mf"
	if cmp -s "$m/$mf" "$d/$mf"; then echo "$N: mutation $1 did not change the source"
	else
		run "$m" 2000 >/dev/null 2>&1
		case $? in 0) echo "$N: mutation $1 survived";; 3) echo "$N: mutation $1 does not build (no proof)";; *) k=$((k + 1));; esac
	fi
	rm -rf "$m"
}
W='/^static void t33_rcfg_write_all/,/^}/'
mut inval_dg '/^static void t33_lcache_inval/,/^}/{/t33_lcache.dg_ok = false;/d}'
mut inval_awbg '/^static void t33_lcache_inval/,/^}/{/t33_lcache.awbg_ok = false;/d}'
mut buf_bound '/^static u32 \*t33_mod_buf/,/^}/s/if (id >= T33_MODULES)/if (id > T33_MODULES + 2)/'
mut buf_order '/^static u32 \*t33_mod_buf/,/^}/s/t33_mod_page\[id\] = t32_dma_zpages(0);/t33_mod_page[id] = t32_dma_zpages(1);/'
mut buf_realloc '/^static u32 \*t33_mod_buf/,/^}/s/^\tif (!t33_mod_page\[id\])$/\tif (1)/'
mut buf_quiet '/^static u32 \*t33_mod_buf/,/^}/{/isp_printf(2, "tx-isp-t33: no memory for register list/d}'
mut buf_register '/^static u32 \*t33_mod_buf/,/^}/s/t33_rc_register(id);/t33_mod_page[id] = t32_dma_zpages(0);/'
mut wb_words '/^static void t33_list_wb/,/^}/s/u32 m = id < 32 ? lo : hi;/u32 m = id < 32 ? hi : lo;/'
mut wb_all '/^static void t33_list_wb/,/^}/s/if (!(m \& (1U << (id \& 31))) || !t33_mod_page\[id\])/if (!t33_mod_page[id])/'
mut wb_nopage '/^static void t33_list_wb/,/^}/s/if (!(m \& (1U << (id \& 31))) || !t33_mod_page\[id\])/if (!(m \& (1U << (id \& 31))))/'
mut wb_dir '/^static void t33_list_wb/,/^}/s/len, DMA_TO_DEVICE);/len, DMA_TO_DEVICE + 1);/'
mut wb_tmo_len '/^static void t33_list_wb/,/^}/s/len = PAGE_SIZE << T33_TMO_LIST_ORDER;/len = PAGE_SIZE;/'
mut wb_none '/^static void t33_list_wb/,/^}/{/dma_cache_sync(NULL, (void \*)t33_mod_page\[id\], len, DMA_TO_DEVICE);/d}'
mut done_keep_bit '/^static void t33_mod_done/,/^}/{/t33_mod_built \&= ~(1ULL << id);/d}'
mut done_zero_len '/^static void t33_mod_done/,/^}/s/if (len < 0) {/if (len <= 0) {/'
mut done_cache '/^static void t33_mod_done/,/^}/{/t33_lcache_inval();/d}'
mut done_rinit '/^static void t33_mod_done/,/^}/{/t33_rinit_apply(id);/d}'
mut done_bit '/^static void t33_mod_done/,/^}/s/t33_mod_built |= 1ULL << id;/t33_mod_built |= 1U << (id \& 31);/'
mut all_cache "$W"'{/t33_lcache_inval();/d}'
mut all_unbuilt "$W"'s/if (!rcfg_pages || !t33_mod_built)/if (!rcfg_pages)/'
mut all_nopages "$W"'s/if (!rcfg_pages || !t33_mod_built)/if (!t33_mod_built)/'
mut all_table_clear "$W"'s/memset(table, 0, T32_RCFG_TABLE_WORDS \* 4);/memset(table, 0, T32_RCFG_TABLE_WORDS * 2);/'
mut all_table_over "$W"'s/memset(table, 0, T32_RCFG_TABLE_WORDS \* 4);/memset(table, 0, T32_RCFG_TABLE_WORDS * 4 + 4);/'
mut all_lsf "$W"'s/|| (T33_NOT_AT_STREAMON \& (1ULL << i)))/)/'
mut all_unbuilt_list "$W"'s/if (!(t33_mod_built \& (1ULL << i)) ||/if (!t33_mod_page[i] ||/'
mut all_slot "$W"'s/table\[i\] = virt_to_phys/table[i + 1] = virt_to_phys/'
mut all_hi_bit "$W"'s/hi |= 1U << (i - 32);/hi |= 1U << (i - 31);/'
mut all_no_wb "$W"'{/^\tt33_list_wb(lo, hi);$/d}'
mut all_wb_late "$W"'{/^\tt33_list_wb(lo, hi);$/d;s/^\tt33_rcfg_runs++;$/\tt33_list_wb(lo, hi);\n\tt33_rcfg_runs++;/}'
mut all_no_wmb "$W"'{/^\twmb();$/d}'
mut all_trig_hi "$W"'s/isp_wr(T33_RCFG_TRIG_HI, hi);/isp_wr(T33_RCFG_TRIG, hi);/'
mut all_trig_zero "$W"'s/^\tif (lo)$/\tif (1)/'
mut all_vendor_lo "$W"'s/lo = t33_rcfg_module;/lo = 0;/'
mut all_vendor_twice "$W"'s/^\t\tgoto wait;$/\t\t;/'
mut all_errors "$W"'{/t33_rc_errors++;/d}'
mut all_wait_t33 "$W"'s/for (i = 0; i < 1001; i++) {/for (i = 0; i < 1000; i++) {/'
mut all_wait_t32 "$W"'s/for (i = 0; i < 1000; i++) {/for (i = 0; i < 999; i++) {/'
mut all_wait_or "$W"'s/if (!isp_rd(T33_RCFG_TRIG) \&\& !isp_rd(T33_RCFG_TRIG_HI))/if (!isp_rd(T33_RCFG_TRIG) || !isp_rd(T33_RCFG_TRIG_HI))/'
mut all_wait_lo_only "$W"'s/if (!isp_rd(T33_RCFG_TRIG) \&\& !isp_rd(T33_RCFG_TRIG_HI))/if (!isp_rd(T33_RCFG_TRIG))/'
mut all_clr28 "$W"'{/isp_wr(T33_RCFG_CLR28, 0);/d}'
mut all_clr2c "$W"'{/isp_wr(T32_RDMA_IRQ_CLR, 0);/d}'
mut all_sleep "$W"'s/msleep(5);/msleep(1);/'
mut all_udelay "$W"'s/udelay(1);/udelay(10);/'
mut all_timeout_count "$W"'{/t33_rcfg_timeouts++;/d}'
mut all_failed "$W"'{/t33_rcfg_failed = true;/d}'
mut all_runs "$W"'{/t33_rcfg_runs++;/d}'
mut all_mark "$W"'s/t33_mod_mark(lo \& T33_INIT_REFRESH);/t33_mod_mark(lo);/'
mut all_awb "$W"'s/t33_awb_refresh = !!(lo \& (1U << T33_MOD_AWB));/t33_awb_refresh = true;/'
mut all_tmo_flag "$W"'s/\[T33_TMOA_FLAG\] = 0;/[T33_TMOA_FLAG] = 1;/'
mut all_first_fe "$W"'s/t33_first_fe = true;/t33_first_fe = false;/'
mut all_mdns "$W"'s/t33_mdns_init_flag = 1;/t33_mdns_init_flag = 0;/'
mut def_refresh 's/^#define T33_INIT_REFRESH\t0x007e73dcU$/#define T33_INIT_REFRESH\t0x007e73ddU/'
mut def_trig 's/^\(#define T33_RCFG_TRIG[[:space:]]*\)0x22010U/\10x22018U/' t32/tx_isp_t32_rcfg33.h
mut def_trig_hi 's/^\(#define T33_RCFG_TRIG_HI[[:space:]]*\)0x22014U/\10x22010U/' t32/tx_isp_t32_rcfg33.h
mut def_modules 's/^\(#define T33_MODULES[[:space:]]*\)40$/\139/' t32/tx_isp_t32_rcfg33.h
mut def_lsf 's/^\(#define T33_MOD_LSF[[:space:]]*\)37$/\136/' t32/tx_isp_t33_lsf.h
mut def_tmo_words 's/^\(#define T33_TMO_LIST_WORDS[[:space:]]*\)0x6a5U/\10x3ffU/' t32/tx_isp_t32_rcfg33.h
echo "$N: $k/$n source mutations killed"
[ $k -eq $n ] && [ $n -gt 0 ]
