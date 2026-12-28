#!/bin/sh
# check_t41_debug_tools_2169.sh [--mutate]   (openimp #2169)
# T41 memory: the lab tools (heap / proc watch, RAW inject, AWB dump) are only built with TX_ISP_T41_DEBUG_TOOLS=y, the
# other build has an empty hook for each of them; the AWB DMA block is taken once per module load; the TMO map
# workspaces go back at the stream end (tisp_tmo_deinit).  Host half: tests/tx_isp_t41_awb_runtime_test.c.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
no() { echo "check_t41_debug_tools_2169: $1"; return 1; }
objs() { # Kbuild, option value: the object list as make sees it
	printf 'include %s\nall:\n\t@echo $(tx-isp-t41-objs) $(ccflags-y)\n' "$1/Kbuild" > "$T/mk"
	make -s -f "$T/mk" src="$1" cc-option= ${2:+TX_ISP_T41_DEBUG_TOOLS=$2} OTX_BUILD_ID=x all 2>/dev/null
}
all() {
	d=$(objs "$1" "") y=$(objs "$1" y)
	for o in heapwatch procwatch rawinject; do
		case " $d " in *" tx_isp_t41_$o.o "*) no "$o is in the default build"; return 1;; esac
		case " $y " in *" tx_isp_t41_$o.o "*) ;; *) no "$o is missing with TX_ISP_T41_DEBUG_TOOLS=y"; return 1;; esac
		for f in $(sed -n 's/^\(void\|int\) \(t41_[a-z_]*\)(.*[^;]$/\2/p' "$1/tx_isp_t41_$o.c" | sort -u); do
			grep -q "^\(void\|int\) $f(.*{.*}" "$1/tx_isp_t41_dbgtools_off.c" || { no "no empty hook for $f"; return 1; }
		done
	done
	case " $d " in *" tx_isp_t41_dbgtools_off.o "*) ;; *) no "the empty hooks are missing in the default build"; return 1;; esac
	case " $y " in *" tx_isp_t41_dbgtools_off.o "*) no "both variants are linked"; return 1;; esac
	case " $y " in *" -DTX_ISP_T41_DEBUG_TOOLS "*) ;; *) no "define missing"; return 1;; esac
	a=$1/tx_isp_t41_awb_runtime.inc r=$1/tx_isp_t41_recovered.c
	[ "$(grep -c 'defined(TX_ISP_T41_DEBUG_TOOLS)' "$a")" = 1 ] || { no "the AWB dump buffer is taken in every build"; return 1; }
	grep -q 'if (!t41_awb_dma_keep) t41_awb_dma_keep=private_kmalloc(131072' "$a" && ! grep -q 'kfree(s->dma)' "$a" || { no "the AWB DMA block is taken at every init"; return 1; }
	grep -q '^	private_kfree(t41_awb_dma_keep);$' "$r" || { no "the AWB DMA block leaks at rmmod"; return 1; }
	x=$(awk '/^int32_t tisp_tmo_deinit\(uint32_t chan_id\)$/{p=1} p{print} p&&/^}/{exit}' "$r" | tr -d '\n\t')
	echo "$x" | grep -q 'vfree(t41_tmo_map_ws); *t41_tmo_map_ws = NULL; *vfree(t41_tmo_mxu3_ws); *t41_tmo_mxu3_ws = NULL; *mutex_unlock(&t41_tmo_map_lock);' || { no "the TMO workspaces stay after the stream"; return 1; }
}
all "$D" || exit 1
if [ $mut = 1 ]; then
	k=0
	while IFS='|' read -r file e; do
		rm -rf "$T/m"; mkdir "$T/m"; cp "$D"/Kbuild "$D"/*.c "$D"/*.inc "$T/m/"
		sed -i "$e" "$T/m/$file"; cmp -s "$D/$file" "$T/m/$file" && { no "mutant did not apply: $e"; exit 1; }
		all "$T/m" > /dev/null 2>&1 && { no "mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
Kbuild|s/^TX_ISP_T41_DEBUG_TOOLS ?= n/TX_ISP_T41_DEBUG_TOOLS := y/
Kbuild|s/ tx_isp_t41_procwatch.o / /
tx_isp_t41_dbgtools_off.c|/t41_rawinject_exit/d
tx_isp_t41_awb_runtime.inc|s/if (s) vfree(s);/if (s) { private_kfree(s->dma); vfree(s); }/
tx_isp_t41_recovered.c|/^	private_kfree(t41_awb_dma_keep);$/d
tx_isp_t41_recovered.c|s/^    vfree(t41_tmo_mxu3_ws);$//
M
	echo "check_t41_debug_tools_2169: $k/6 mutants killed"
fi
echo "check_t41_debug_tools_2169: ok"
