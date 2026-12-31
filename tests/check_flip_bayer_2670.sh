#!/bin/sh
# check_flip_bayer_2670.sh [driver] [--mutate]   (openimp #2670)
# Live sensor flip: with some sensors the Bayer order follows the flip. The T41 core must write the new order at the next
# interrupt (stock ISR 0x7489c), the 7.x sensor bridges of T31 and T41 must report it. Before, red and blue were swapped.
# Host run of the flip functions of both bridges (v4l2_flip_bayer_2670.c); the interrupt handler against the vendor module:
# tools/ko_emu/oracle_t41_flip_bayer_2670.py (T41_NOINL_O, T41_OEM_KO, unicorn / pyelftools; else a source check and SKIP).
d=${1:-$(dirname "$0")/../driver}; t=$(cd "$(dirname "$0")" && pwd); n=check_flip_bayer_2670
C=t41/tx_isp_t41_recovered.c; H=t41/tx_isp_t41_v4l2_mbus.h; T41=t41/tx_isp_t41_v4l2_sensor.c; T31=t31/tx_isp_v4l2_sensor.c
if [ "$2" = --mutate ]; then
	FLIP_NO_ORACLE=1 sh "$0" "$d" >/dev/null 2>&1 || { echo "$n: unmutated source fails"; exit 1; }
	rc=0; c=0
	mutant() { # file, sed expression
		m=$(mktemp -d); mkdir "$m/t31" "$m/t41"; c=$((c + 1))
		for x in $C $H $T41 $T31; do cp "$d/$x" "$m/$x"; done
		sed -i "$2" "$m/$1"
		if cmp -s "$m/$1" "$d/$1"; then echo "$n: mutant does not apply: $1 $2"; rc=1
		elif FLIP_NO_ORACLE=1 sh "$0" "$m" >/dev/null 2>&1; then echo "$n: mutant not caught: $1 $2"; rc=1; fi
		rm -rf "$m"
	}
	mutant $T41 's/s->sensor.video.mbus_change = 1;/s->sensor.video.mbus_change = 0;/'
	mutant $T41 's/video.shvflip = s->hflip || s->vflip;/video.shvflip = 0;/'
	mutant $T41 's/video->mbus.code = bayer->vi_fmt;/if (!video->mbus.code) video->mbus.code = bayer->vi_fmt;/'
	mutant $T31 's/sensor->video.mbus.code = fmt.format.code;//'
	mutant $T31 's/WRITE_ONCE(sensor->video.mbus_change, 1);//'
	mutant $T31 's/	return ret ? ret : err;/	return err;/'
	mutant $C 's/^        t41_isr_bayer_change((struct t41_sync_core \*)core);/        ;/'
	mutant $C 's/^    WRITE_ONCE(video->mbus_change, 0);//'
	[ $rc = 0 ] && echo "$n: $c mutants caught"; exit $rc
fi
fail() { echo "$n: $1"; exit 1; }
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
fn() { awk -v f="$2" 'index($0, "static int " f "(") == 1{on=1} on{print} on&&/^}/{exit}' "$d/$1"; }
fn $T41 t41_v4l2_sensor_read_fmt > "$w/bridge.inc"; fn $T41 t41_v4l2_sensor_set_vflip >> "$w/bridge.inc"
${HOSTCC:-cc} -DT41 -Wall -Wextra -Werror -Wno-unused-function -O1 -I"$w" -I"$d/t41" -o "$w/t41" "$t/v4l2_flip_bayer_2670.c" || fail "t41: host build"
fn $T31 tx_v4l2_sensor_read_fmt > "$w/bridge.inc"; fn $T31 tx_v4l2_sensor_set_vflip >> "$w/bridge.inc"
${HOSTCC:-cc} -DT31 -Wall -Wextra -Werror -Wno-unused-function -O1 -I"$w" -o "$w/t31" "$t/v4l2_flip_bayer_2670.c" || fail "t31: host build"
r=0
for s in t41 t31; do "$w/$s" > "$w/out" || { sed "s/^/$n: $s: /" "$w/out" | head -4; r=1; }; done
[ $r = 0 ] || exit 1
# the core acts only with shvflip == 1
grep -q '^	s->sensor.video.shvflip = s->hflip || s->vflip;' "$d/$T41" || fail "t41: shvflip not set, the core ignores the new order"
[ "$(grep -c '^        t41_isr_bayer_change((struct t41_sync_core \*)core);' "$d/$C")" = 1 ] || fail "t41: the interrupt does not look at mbus_change"
awk '/^static void t41_isr_bayer_change\(/{on=1} on{print} on&&/^}/{exit}' "$d/$C" | grep -q '^    WRITE_ONCE(video->mbus_change, 0);' || fail "t41: mbus_change stays set"
PY=${T41_UC_PY:-python3}
if [ -n "${FLIP_NO_ORACLE:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: bridges and source ok, oracle SKIP (T41_NOINL_O / python3 unicorn+pyelftools)"; exit 0
fi
V=${T41_OEM_KO:-}; [ -r "$V" ] || V=-
out=$("$PY" "$t/../tools/ko_emu/oracle_t41_flip_bayer_2670.py" "$V" "$T41_NOINL_O" 2>&1 | tail -3)
echo "$out" | grep -q ', 0 mismatches$' || fail "oracle: $out"
echo "$n: OK ($out)"
