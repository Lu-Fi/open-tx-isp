#!/bin/sh
# check_picture.sh SOC [--mutate]: the same picture through the stock module and through ours (picture.py).
# Inputs, each missing one is red with its name, there is no SKIP:
#   <SOC>_OEM_KO        vendor module
#   FLOW_<SOC>_SENSOR   sensor module that belongs to it (vendor or thingino build, same kernel)
#   FLOW_<SOC>_BIN      its tuning bin
#   kernel tree and compiler as for build_ko.sh
# --mutate: plants the faults of openimp #2666 and #2669 (own target, not part of the check).  FLOW_DIR = keep the build there.
set -u
soc=${1:?soc}; N=picture_$soc; H=$(cd "$(dirname "$0")" && pwd); D=${FLOW_DIR:-}
U=$(echo "$soc" | tr a-z A-Z)
[ -n "$D" ] || { D=$(mktemp -d) || exit 1; trap 'rm -rf "$D"' EXIT; }
red() { echo "$N: RED: $*"; exit 1; }
python3 -c 'import unicorn, elftools' 2>/dev/null || red "INPUT MISSING: python3 with unicorn and pyelftools"
case $soc in t41) ;; *) red "no picture flow for $soc yet" ;; esac
ko=$(printenv "${U}_OEM_KO"); sensor=$(printenv "FLOW_${U}_SENSOR"); bin=$(printenv "FLOW_${U}_BIN")
[ -s "$ko" ] || red "INPUT MISSING: ${U}_OEM_KO (vendor module) ${ko:-is not set}"
[ -s "$sensor" ] || red "INPUT MISSING: FLOW_${U}_SENSOR (sensor module) ${sensor:-is not set}"
[ -s "$bin" ] || red "INPUT MISSING: FLOW_${U}_BIN (tuning bin) ${bin:-is not set}"
build() { "$H/build_ko.sh" "$soc" "$@" && sh "$H/link_sensor.sh" "$1" "$sensor"; }
build "$D/k" || red "see the lines above"
mkdir -p "$D/stock" && cp "$ko" "$D/stock/tx-isp.o" && cp "$D/k/cross" "$D/k/offs.txt" "$D/stock/" && sh "$H/link_sensor.sh" "$D/stock" "$sensor" || red "the vendor module does not link with the sensor"
if [ "${2:-}" != --mutate ]; then
	python3 "$H/picture.py" "$soc" "$D/stock" "$D/k" "$bin" || red "see the lines above"
	echo "$N: ok"; exit 0
fi
k=0
while IFS='|' read -r what find put want; do
	rm -rf "$D/drv"; cp -r "$H/../../driver" "$D/drv"
	python3 "$H/plant.py" "$D/drv/$soc/tx_isp_${soc}_recovered.c" "$find" "$put" || red "mutant does not apply: $what"
	build "$D/m" "$D/drv" > "$D/m.log" 2>&1 || { tail -3 "$D/m.log"; red "mutant did not build: $what"; }
	python3 "$H/picture.py" "$soc" "$D/stock" "$D/m" "$bin" > "$D/m.log" 2>&1 && red "mutant survived: $what"
	grep -q "RED $want" "$D/m.log" || { tail -5 "$D/m.log"; red "mutant noticed for another reason: $what"; }
	k=$((k + 1)); echo "$N: noticed: $what ($(grep 'values wrong' "$D/m.log" | cut -d, -f3))"
done <<'MUT'
demosaic reload without its gain (openimp #2666)|return tisp_dmsc_all_reg_refresh(channel, info && info[2] <= (16U << 16) ? info[2] : 0);|return ((int32_t (*)(uint32_t))(uintptr_t)tisp_dmsc_all_reg_refresh)(channel);|0a0
white balance gets the shifted exposure (openimp #2669)|t41_native_awb_exposure(gain, ev_plain)|t41_native_awb_exposure(gain, (uint32_t)min_t(uint64_t, exposure, UINT_MAX))|state awb
MUT
echo "$N: $k planted faults noticed"
