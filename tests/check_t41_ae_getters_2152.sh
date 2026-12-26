#!/bin/sh
# check_t41_ae_getters_2152.sh [--mutate]   (openimp #2152)
# T41 AE getters report what the vendor AE runs:
#  - GetAeScenceAttr +36 = stock tisp_ae_api_get_scene_luma (tx-isp-t41.ko 0x2ba88, called at 0x2bd14); was always 0
#  - GetAeExprInfo +32 / +36 (AeDGain / AeIspDGain) and the same rows of /proc/jz/isp/isp-m0 = ae_cache +584 / +588
#  - the integration limits follow a frame rate change (#2150)
#    (stock api_ae_get_exprinfo_attr 0x2ab80 copies the 32 bytes at ae_cache +576); were the constant 1024
# Source guard (+ --mutate); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_ae_scene_luma_2152.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" 'index($0,h)==1&&!/;$/{p=1} p{print} p&&/^}/{exit}' "$1"; }
no() { echo "check_t41_ae_getters_2152: $1"; return 1; }
src() {
	fn "$1" 'static void t41_vae_scene_get(' > "$T/a"; fn "$1" 'static int t41_tuning_copy_ae_expr(' > "$T/b"
	fn "$2" 'int32_t t41_vae_calc_process(' > "$T/c"; fn "$1" 'static int t41_isp_status_show(' > "$T/d"
	grep -q 'tisp_ae_api_get_scene_luma(0, &scene);' "$T/a" && grep -q 't41_sc_st32(out, 36, scene);' "$T/a" || { no "GetAeScence +36 must be the scene luma"; return 1; }
	grep -q 'memcpy(response + 32, &sensor_dgain, 4);' "$T/b" && grep -q 'memcpy(response + 36, &isp_dgain, 4);' "$T/b" || { no "GetAeExprInfo words 8 / 9 must be the AE digital gains"; return 1; }
	grep -q 'sensor_dgain, \*(u32 \*)(rz + 8));' "$T/c" && grep -q '\.isp_dgain, dg);' "$T/c" || { no "the AE pass must mirror ae_cache +584 / +588"; return 1; }
	grep -q 'max_integration = \*(u32 \*)(cache + 0x270);' "$T/c" && grep -q 'min_integration = \*(u32 \*)(cache + 0x260);' "$T/c" || { no "the reported integration limits must be those the AE runs (#2150)"; return 1; }
	grep -q '"AeDGain : %d\\n", ae->sensor_dgain' "$T/d" && grep -q '"AeIspDGain : %d\\n", ae->isp_dgain' "$T/d" || { no "isp-m0 must print the AE digital gains"; return 1; }
}
f=$D/tx_isp_t41_recovered.c; v=$D/tx_isp_t41_vae.h
src "$f" "$v" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in '/t41_sc_st32(out, 36, scene);/d' 's/memcpy(response + 32, &sensor_dgain, 4);/memcpy(response + 32, \&isp_dgain, 4);/' \
		'/memcpy(response + 36, &isp_dgain, 4);/d' 's/ae->isp_dgain ?: T41_ISP/T41_ISP/' 's/(rz + 8));/(rz + 4));/' '/\.isp_dgain, dg);/d' '/max_integration = \*(u32 \*)(cache + 0x270);/d'; do
		sed "$e" "$f" > "$T/m.c"; sed "$e" "$v" > "$T/m.h"
		cmp -s "$f" "$T/m.c" && cmp -s "$v" "$T/m.h" && { no "source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" "$T/m.h" >/dev/null && { no "source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_ae_getters_2152: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_ae_getters_2152: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_ae_scene_luma_2152.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-1500}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_ae_getters_2152: oracle FAIL: $out"; exit 1; }
echo "check_t41_ae_getters_2152: ok ($out)"
