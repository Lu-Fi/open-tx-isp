#!/bin/sh
# check_t21_split_helpers2_539.sh [--mutate]   (openimp #539: new names of the T21 de-lift steps, proven against the stock ko)
#
# Helpers that the readable rewrites split out; in the stock module the same code sits inline in the parent:
#   t21_s_ctrl_core, t21_s_ctrl_noop   apical_isp_core_ops_s_ctrl (tx-isp-t21.ko 0x3c90)
#   t21_g_ctrl_noop                    apical_isp_core_ops_g_ctrl (0x4f9c)
#   t21_sensor_forward_ioctl           subdev_sensor_ops_ioctl (0x30d0)
#   L_tisp_ae_g_min                    clone for tisp_g_ae_min (t21_aeleaf_539_check.sh)
# Proof: the vendor oracles of the parents pass; with --mutate every single-instruction mutant inside the helpers must
# fail them (tools/ko_emu/mut_t21_helpers.py).
# Typed tables, now initialised data of the stock size instead of run-time patched buffers: fs_channel_ops,
# ispcore_sensor_ops, isp_drivers, link1, tx_isp_devices, vic_subdev_internal_ops, vin_subdev_internal_ops.
# Proof: word for word against the stock tables, pointers by name (tools/ko_emu/cmp_t21_typed_data.py).
# Needs T21_OEM_KO, T21_RECOVERED_O, T21_RECOVERED_NOINL_O and python3 unicorn + pyelftools, else SKIP.
N=check_t21_split_helpers2_539
H=$(cd "$(dirname "$0")" && pwd); K=$H/../tools/ko_emu
mut=; [ "${1:-}" = "--mutate" ] && mut=1
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_O:-}" ] || [ ! -r "${T21_RECOVERED_NOINL_O:-}" ] ||
	! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T21_OEM_KO / T21_RECOVERED_O / T21_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
T21_ORACLE_STRICT=1
export T21_ORACLE_STRICT
python3 "$K/cmp_t21_typed_data.py" "$T21_OEM_KO" "$T21_RECOVERED_O" ${mut:+--mutate} || { echo "$N: FAIL (typed tables)"; exit 1; }
for g in t21_s_ctrl_oracle.sh t21_g_ctrl_oracle.sh t21_sensor_ioctl_oracle.sh t21_aeleaf_539_check.sh; do
	case $g in t21_sensor*) n=1500 ;; *) n=12 ;; esac
	out=$(N=$n sh "$H/$g" 2>&1) || { echo "$out" | tail -5; echo "$N: FAIL ($g)"; exit 1; }
	case "$out" in *SKIP*) echo "$out" | grep SKIP; echo "$N: FAIL ($g skipped)"; exit 1 ;; esac
	echo "$N: $(echo "$out" | tail -1)"
done
if [ -n "$mut" ]; then
	python3 "$K/mut_t21_helpers.py" "$T21_OEM_KO" "$T21_RECOVERED_NOINL_O" --jobs "${JOBS:-4}" || { echo "$N: FAIL (helper mutants)"; exit 1; }
fi
echo "$N: oracle ok"
