#!/bin/sh
# check_t32_gc4653_port.sh [sensor-src/t32/gc4653.c]   (Lu-Fi/openimp#923 #924)
# Source guard: the T32 gc4653 port has the vendor PRJ007 stream-on / stream-off lists and the INIT state
# at stream-off (gc4653.c:449 / :463 / :986), vts - 8 / min 2 integration limits (:1166 / :736) and the
# vendor analog gain table up to 409249 without sensor digital gain; again.max 327680 (32x) like the PRJ007 module's
# vendor ko H20260122a (ca291442: gc4653_alloc_again clamps at .data+0x49c = 0x50000, #1321).
f=${1:-$(dirname "$0")/../sensor-src/t32/gc4653.c}
[ -f "$f" ] || { echo "usage: $0 [gc4653.c]" >&2; exit 2; }
fail() { echo "check_t32_gc4653_port: $1"; exit 1; }
list() { awk -v n="$1" '$0 ~ "^static struct regval_list " n "\\[\\]"{p=1;next} p&&/^};/{exit} p&&/\{0x/{gsub(/[ \t{}]/,"");printf "%s;",$0}' "$f"; }
on=$(list sensor_stream_on); off=$(list sensor_stream_off)
[ "$on" = "0x0320,0x77,;0x0334,0x40,;0x0324,0xc8,;0x0317,0x00,;0x0180,0x46,;0x03fe,0x10,;0x03fe,0x00,;0x031d,0x2d,;0x0100,0x09,;0x031d,0x28,;" ] || fail "stream-on list differs from the vendor: $on"
[ "$off" = "0x031d,0x2d,;0x0180,0x06,;0x0100,0x08,;0x0324,0x88,;0x0334,0x00,;0x0320,0x66,;0x0317,0x01,;0x031d,0x28,;" ] || fail "stream-off list differs from the vendor: $off"
awk '/^static int sensor_s_stream\(/{p=1} p&&/sensor_stream_off\);/{o=1} p&&o&&/video.state = TX_ISP_MODULE_INIT/{ok=1} p&&/^}/{exit} END{exit !ok}' "$f" || fail "s_stream(0) does not set the state to INIT"
grep -q 'integration_time.max = vts - 1;' "$f" && fail "linear integration max vts - 1 (vendor vts - 8)"
grep -q 'integration_time.max = vts - 8;' "$f" || fail "no vts - 8 integration max"
grep -q '1920 - 1;' "$f" && fail "default integration max 1920 - 1 (vendor - 8)"
grep -q '^	.integration_time.min = 2,' "$f" || fail "integration min is not 2"
grep -q '\.again\.max = 327680,' "$f" || fail "again.max != 327680 (module vendor ko: 32x, #1321)"
grep -q '0x19, 0x3c, 0x1, 0x4b, 0x35, 0x10, 0x42, 0x80, 0x01, 0x00, 409249}' "$f" || fail "again table index 0x19 is not the vendor analog row"
grep -q '0x15, 0x9c' "$f" && fail "again table still holds the 32x code above index 0x14"
# PRJ007 timing of the module vendor ko (H20260122a, ca291442, #1336): init list = .data 0x1e4 (140 writes, md5 of the
# normalised "reg,val,;" string), 30/1 fps window, MIPI 864, MCLK 24 MHz, sclk 1600 * 1500 * 30, hts = 0x0342[3:0] 0x0343.
ini=$(awk '$0 ~ /^static struct regval_list sensor_init_regs_2560_1440_30fps_mipi\[\]/{p=1;next} p&&/^};/{exit} p&&/\{0x/{sub(/\/\*.*|\/\/.*/,"");gsub(/[ \t{}]/,"");printf "%s;",tolower($0)}' "$f" | md5sum | cut -d' ' -f1)
[ "$ini" = aafbee1c7afa691c926bc6ecee1f61d0 ] || fail "linear init list differs from the module vendor ko (md5 $ini)"
grep -q '^		.fps = 30 << 16 | 1,' "$f" || fail "linear window is not 30/1 fps"
grep -q '^	.clk = 864,' "$f" || fail "linear MIPI clk is not 864"
grep -q 'private_clk_set_rate(sensor->mclk, 24000000);' "$f" || fail "MCLK is not 24 MHz"
grep -q '^#define SENSOR_SUPPORT_30FPS_SCLK (1600 \* 1500 \* 30)' "$f" || fail "linear sclk is not 1600 * 1500 * 30"
grep -q 'hts = ((hts & 0x0f) << 8) | tmp;' "$f" || fail "linear set_fps hts is not 0x0342[3:0] 0x0343"
grep -q 'sensor_attr.total_height = 1920;' "$f" && fail "linear total height 1920 (T40 timing, vendor 1500)"
# fps words like the module vendor ko (ca291442, #1355): attr_set (0x2e4, used by set_mode / hvflip) writes fps.min = 1/1 and
# never fps.value / mbus.code; init (0x378) and probe (0x918) write code, fps.value = fps.max = window fps, apply_delay 1.
# A flip after set_fps reset video.fps to 30/1 before (GetSensorFPS 30/1 while the sensor ran 25 fps).
body() { awk -v n="$1" '$0 ~ "^static (int|void) " n "\\("{p=1} p{print} p&&/^}/{exit}' "$f"; }
sa=$(body sensor_set_attr); mw=$(body sensor_set_mode_words)
[ -n "$sa" ] && [ -n "$mw" ] || fail "sensor_set_attr / sensor_set_mode_words not found"
echo "$sa" | grep -q 'fps.value\|mbus.code' && fail "sensor_set_attr writes fps.value or mbus.code (vendor attr_set does not, #1355)"
echo "$sa" | grep -q 'video.fps.min = 1 << 16 | 1;' || fail "sensor_set_attr does not set fps.min = 1/1 (vendor 0x10001)"
for w in 'mbus.code = wsize->mbus_code;' 'fps.value = wsize->fps;' 'fps.max = wsize->fps;' 'fps.apply_delay = 1;'; do
	echo "$mw" | grep -qF "$w" || fail "sensor_set_mode_words lacks '$w'"
done
[ "$(body sensor_init | grep -c 'sensor_set_mode_words(sensor);')" = 1 ] || fail "sensor_init does not set the mode words"
[ "$(grep -c 'sensor_set_mode_words(sensor);' "$f")" -ge 2 ] || fail "probe does not set the mode words"
echo "check_t32_gc4653_port: ok"
