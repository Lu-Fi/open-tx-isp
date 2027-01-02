#!/bin/sh
# check_flow.sh SOC [--mutate] [PART ...]: the module that ships, driven like the kernel, the streamer and the hardware drive it
#   load     check_ko_symbols.sh: every symbol it needs is exported by that kernel.  load.py: load, probe, unload, load again,
#            with the default parameters and with the ones the firmware passes; nothing it took may be left
#   restart  restart.py: every later stream start sets the hardware like the first one
#   kept     kept.py (T10, T20): settings of the application stay over day / night and a restart, and go away when they are taken back
#   calls    calls.py (T10, T20, T31): every call in every state of the stream, stock module against ours; a second program during a stop
#   picture  picture.py: day, night, warm light, dark: the same registers and sensor writes as the stock module
#   settings picture.py: the same while exposure, gain limits, white balance and picture controls are set by hand (T10, T20: inside picture)
#   shipped  picture.py: the same with the module parameters and switches of the image.  Judged by the values that are reached; T10, T20 within
#            the limits of cam20.py
# Everything from outside the repository comes from one directory, <SOC>_FLOW_KIT (make_kit.sh).  Without it the test is red:
# There is no SKIP, a run without its inputs has not tested anything.
# --mutate: the faults of mutants.txt are planted one by one and each has to be noticed (own target, not part of the check).
# FLOW_DIR = keep the builds there.  FLOW_MUTANTS = another list.
set -u
soc=${1:?soc}; shift; mut=; [ "${1:-}" = --mutate ] && { mut=1; shift; }; 
case $soc in t23|t40|t41|t32|t33) all="load restart picture settings shipped" ;; t21|t31) all="load restart calls picture settings shipped" ;; *) all="load restart kept calls picture shipped" ;; esac
parts=${*:-$all}; case $soc in t10|t20|t32|t33) frames="--frames 12" ;; t40) frames="--frames 14" ;; t21|t23|t31) frames="--frames 20" ;; *) frames= ;; esac; long=30; case $soc in t21|t23|t31) long=60 ;; t41) long=40 ;; t33) long=20 ;; esac
N=flow_$soc; H=$(cd "$(dirname "$0")" && pwd); D=${FLOW_DIR:-}; U=$(echo "$soc" | tr a-z A-Z)
[ -n "$D" ] || { D=$(mktemp -d "${TMPDIR:-/tmp}/flow.XXXXXX") || exit 1; trap 'rm -rf "$D"' EXIT; }
red() { echo "$N: RED: $*"; exit 1; }
python3 -c 'import unicorn, elftools' 2>/dev/null || red "INPUT MISSING: python3 with unicorn and pyelftools"
kit=$(printenv "${U}_FLOW_KIT") || red "INPUT MISSING: ${U}_FLOW_KIT is not set (directory made by tests/flow/make_kit.sh)"
for f in linux/Module.symvers linux/scripts/mod/modpost host/bin/mipsel-linux-gcc stock.ko sensor.ko sensor.bin; do
	[ -s "$kit/$f" ] || red "INPUT MISSING: $kit/$f (made by tests/flow/make_kit.sh)"
done
need=; case $soc in		# parameters of the images (package/open-tx-isp, board configs)
t10) fw="" need="kernel.o" ;;
t20) fw="isp_clk=100000000" need="kernel.o" ;;
t21) fw="isp_clk=100000000" ;;
t23) fw="direct_mode=0 isp_memopt=1 print_level=1 fast_start=1" ;;
t31) fw="isp_clk=200000000 print_level=1 isp_memopt=1" ;;
t40) fw="isp_clk=300000000 print_level=1" ;;
t41) fw="clk_name=vpll isp_clk=300000000 clka_name=sclka isp_clka=550000000 clks_name=sclka isp_clks=550000000 direct_mode=0 tx_isp_bringup_level=3" ;;
t32) fw="print_level=1 clk_name=sclka clks_name=sclka clka_name=sclka clkv_name=sclka isp_clk=300000000 isp_clka=600000000 isp_clks=600000000 isp_clkv=600000000" ;;
t33) fw="isp_memopt=1 print_level=1 clk_name=mpll isp_clk=325000000 clkv_name=mpll isp_clkv=325000000 direct_mode=1 ivdc_mem_line=1080 ivdc_threshold_line=800 isp_memopt=1500" ;;
*) red "no flow test for $soc yet" ;;
esac
kobj=; [ -z "$need" ] || kobj=$kit/$need; [ -z "$kobj" ] || [ -s "$kobj" ] || red "INPUT MISSING: $kobj (KERNEL_OBJS of tests/flow/make_kit.sh)"
build() { "$H/build_ko.sh" "$soc" "$@" && sh "$H/link_sensor.sh" "$1" "$kit/sensor.ko" "$kobj"; }	# DIR [driver tree]
part() {	# PART DIR
	case $1 in
	load)
		CROSS_COMPILE=$(cat "$2/cross") sh "$H/../check_ko_symbols.sh" "$2/Module.symvers" "$2/tx-isp.ko" &&
			python3 "$H/load.py" "$soc" "$2" "$H/params_$soc.txt" --known "$H/known.txt" &&
			python3 "$H/load.py" "$soc" "$2" "$H/params_$soc.txt" --known "$H/known.txt" --opts "$fw" ;;
	restart) python3 "$H/restart.py" "$soc" "$2" "$kit/sensor.bin" ;;
	kept) python3 "$H/kept.py" "$soc" "$2" "$kit/sensor.bin" ;;
	calls) python3 "$H/calls.py" "$soc" "$D/stock" "$2" "$kit/sensor.bin" ;;
	picture) python3 "$H/picture.py" "$soc" "$D/stock" "$2" "$kit/sensor.bin" $frames ;;
	settings) python3 "$H/picture.py" "$soc" "$D/stock" "$2" "$kit/sensor.bin" $frames --settings ;;
	shipped)	# T33: without direct mode, the encoder side of it is not modelled (ioctls that hand over its memory)
		FLOW_FW=$(echo "$fw" | sed 's/direct_mode=1 ivdc_mem_line=[0-9]* ivdc_threshold_line=[0-9]*//') python3 "$H/picture.py" "$soc" "$D/stock" "$2" "$kit/sensor.bin" --frames $long --shipped || return 1
		case $soc in t10|t20) python3 "$H/picture.py" "$soc" "$D/stock" "$2" "$kit/sensor.bin" --frames 30 --source ;; esac ;;
	*) red "no part $1" ;;
	esac
}
build "$D/k" || red "see the lines above"
offs=$D/k/offs.txt sen=$kit/sensor.ko	# T32: the stock module is built for another kernel than ours
[ "$soc" != t32 ] || { offs=$kit/stock-offs.txt sen=$kit/stock-sensor.ko; for f in "$offs" "$sen" "$kit/sensor-night.bin"; do [ -s "$f" ] || red "INPUT MISSING: $f"; done; }
mkdir -p "$D/stock" && cp "$kit/stock.ko" "$D/stock/tx-isp.o" && cp "$D/k/cross" "$D/stock/" && cp "$offs" "$D/stock/offs.txt" &&
	sh "$H/link_sensor.sh" "$D/stock" "$sen" "$kobj" || red "the stock module does not link with the sensor driver"
if [ -z "$mut" ]; then
	bad=
	# side by side: the longest part decides the time
	for p in $parts; do { part "$p" "$D/k"; echo $? > "$D/$p.rc"; } > "$D/$p.log" 2>&1 & done; wait
	for p in $parts; do cat "$D/$p.log"; [ "$(cat "$D/$p.rc")" = 0 ] || bad="$bad $p"; done
	[ -z "$bad" ] || red "$bad"
	echo "$N: ok ($parts)"; exit 0
fi
k=0; miss=0; no() { echo "$N: RED: $*"; miss=$((miss + 1)); }
src=$soc; case $soc in t33) src=t32 ;; t10) src=t20 ;; esac	# built from the driver of the other chip
# columns of mutants.txt: SOC PART | what | file, or - for a kernel call that gets no effect, + for one that is made twice | text | its replacement | what the red line must name
while IFS='|' read -r who what file find put want; do
	who="${who% } "; [ "${who%% *}" = "$soc" ] || continue
	p=${who#* }; p=${p% }; case " $parts " in *" $p "*) ;; *) continue ;; esac
	if [ "$file" = - ] || [ "$file" = + ]; then
		how=--drop; [ "$file" = - ] || how=--twice
		python3 "$H/load.py" "$soc" "$D/k" "$H/params_$soc.txt" $how "$find" > "$D/m.log" 2>&1 && { no "mutant survived: $what"; continue; }
	else
		rm -rf "$D/drv"; cp -r "$H/../../driver" "$D/drv"
		python3 "$H/plant.py" "$D/drv/$src/$file" "$find" "$put" || { no "mutant does not apply: $what"; continue; }
		build "$D/m" "$D/drv" > "$D/m.log" 2>&1 || { tail -3 "$D/m.log"; no "mutant did not build: $what"; continue; }
		part "$p" "$D/m" > "$D/m.log" 2>&1 && { no "mutant survived: $what"; continue; }
	fi
	grep -qE "$want" "$D/m.log" || { tail -5 "$D/m.log"; no "mutant noticed for another reason: $what"; continue; }
	k=$((k + 1)); echo "$N: noticed: $what ($(grep -m1 -E "$want" "$D/m.log" | cut -c1-110))"
done < "${FLOW_MUTANTS:-$H/mutants.txt}"
[ $k -gt 0 ] || red "mutants.txt has no row for $soc $parts"
echo "$N: $k planted faults noticed, $miss not"; [ $miss = 0 ]
