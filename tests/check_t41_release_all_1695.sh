#!/bin/sh
# check_t41_release_all_1695.sh [--mutate]   (openimp #1695, #539)
# T41 ispcore_sensor_ops_release_all_sensor, tx_isp_vin_probe, tx_isp_vin_resume_module and tx_isp_vin_suspend_module
# are readable C rebuilt from the stock tx-isp-t41.ko (0x6f060, 0x5c54, 0x59b4, 0x5b20; suspend returned 0 instead of
# -22 for an invalid subdev).  The lifted release walk always returned 0 and went on after a failed subdev (#1695); stock
# returns the first result that is neither 0 nor -515.
# Source guard on driver/t41/tx_isp_t41_recovered.c (stock facts), --mutate: every source mutant must fail.
# Behaviour proof: tools/ko_emu/oracle_t41_vin_probe.py and oracle_t41_vin_pm.py (Unicorn, stock instructions vs our object) when T41_OEM_KO
# and T41_RECOVERED_O are set.  No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
[ -r "$f" ] || { echo "check_t41_release_all_1695: $f not readable"; exit 1; }
src() {
	body=$(awk '/^int32_t ispcore_sensor_ops_release_all_sensor\(uintptr_t core_addr\)$/{p=1} /^int tx_isp_vin_probe\(struct platform_device \*pdev\)$/{p=1} /^int32_t tx_isp_vin_(resume|suspend)_module\(uintptr_t vin_addr\)$/{p=1} p{print} p&&/^}/{p=0}')
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t41_release_all_1695: $what"; r=1; }
	done <<'LIST'
1@release walk not found@int32_t ispcore_sensor_ops_release_all_sensor(uintptr_t core_addr)
1@release walk does not cover the sixteen remotes@for (i = 0; i < ARRAY_SIZE(core->remote); i++) {
1@release walk does not skip a missing hook@if (!ops || !ops->release_all_sensor)
1@release walk does not return the first real error (#1695)@if (ret != 0 && ret != -ENOIOCTLCMD)
1@release walk does not return the hook result (#1695)@            return ret;
1@vin probe not found@int tx_isp_vin_probe(struct platform_device *pdev)
1@vin probe: allocation failure does not print line 888@isp_printf(2, t41_1139_18, t41_1139_17, 888, t41_1139_17, 888);
1@vin probe: subdev failure does not print line 910 with the board bytes 2 and 3@isp_printf(2, t41_1139_278, t41_1139_17, 910, t41_1139_17, 910, board[2], board[3]);
2@vin probe: failures do not return -ENOMEM (stock li v0,-12)@return -ENOMEM;
1@vin probe: subdev failure does not free the device@private_kfree(vin);
1@vin probe: subdev is not registered with vin_subdev_ops@if (tx_isp_subdev_init(pdev, vin, &vin_subdev_ops)) {
1@vin probe: host pointer +0x110 is not set@vin->sd.host = vin;
1@vin probe: command fops are not installed@vin->sd.fops = (const struct file_operations *)&video_input_cmd_fops;
1@vin probe: state is not 1@vin->state = 1;
2@vin resume / suspend: an invalid subdev does not return -EINVAL (#1695: suspend returned 0)@        return -EINVAL;
1@vin resume: a missing stream hook is not -ENOIOCTLCMD@ret = -ENOIOCTLCMD;
1@vin resume: chip ident hook does not get the chip block +0xb4@sd->ops->core->g_chip_ident(sd, sd->chip);
1@vin resume: stream result is not kept@ret = sd->ops->video->s_stream(sd, &enable);
1@vin resume: enable word is not 1@uint32_t enable = 1;
1@vin suspend: enable word is not 0@uint32_t enable = 0;
LIST
	[ "$(printf '%s\n' "$body" | grep -c 'goto \|return (int)v0;\|__pow2_lut')" = 0 ] || { echo "check_t41_release_all_1695: lifted goto / register artefact is back"; r=1; }
	return $r
}
src < "$f" || exit 1
echo "check_t41_release_all_1695: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t41_release_all_1695: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t41_release_all_1695: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/if (ret != 0 \&\& ret != -ENOIOCTLCMD)$/if (0)/
/^int32_t ispcore_sensor_ops_release_all_sensor(uintptr_t core_addr)$/,/^}/s/^            return ret;$/            break;/
s/if (!ops || !ops->release_all_sensor)/if (!ops)/
s/910, t41_1139_17, 910, board\[2\], board\[3\]/910, t41_1139_17, 910, board[3], board[2]/
/^int tx_isp_vin_probe(struct platform_device \*pdev)$/,/^}/s/^        private_kfree(vin);$/        ;/
s/^    vin->state = 1;$/    vin->state = 2;/
/^int32_t tx_isp_vin_suspend_module(uintptr_t vin_addr)$/,/^}/s/^        return -EINVAL;$/        return 0;/
s/^            ret = -ENOIOCTLCMD;$/            ret = 0;/
s/uint32_t enable = 0;/uint32_t enable = 1;/
MUT
	echo "check_t41_release_all_1695: $k/$k source mutations killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_release_all_1695: oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
for o in oracle_t41_vin_probe oracle_t41_vin_pm; do
	out=$(python3 "$H/../tools/ko_emu/$o.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-600}" 2>&1 | tail -1)
	case "$out" in *" 0 mismatches "*"never run: -"*) ;; *) echo "$out"; echo "check_t41_release_all_1695: $o FAIL"; exit 1;; esac
done
echo "check_t41_release_all_1695: oracle ok (stock == ours, all stock instructions run)"
