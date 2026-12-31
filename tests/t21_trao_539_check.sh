#!/bin/sh
# t21_trao_539_check.sh [--mutate]   (Lu-Fi/openimp#539 T21 de-lift translator tr-fableAO-1222)
# Source guard of forms proven by oracle_auto (tools/ko_emu/hand_t21 specs) against tx-isp-t21.ko:
#   sensor_set_mode @0x90dc: no core / no notify hook / failed hook -> print (function name + mode BYTE, #1803) and
#     return the print's value; else the nine stores and the u16 limit as return value
#   private_reset_tx_isp_module @0xaa40: 500 polls of bit 20 of 0xb00000c4, then the two-step reset release
# Harness rule (test fault 2026-12-23): a KSEG1 literal below 0xb0100000 reads the module image in ko_emu (image base
#   0x10000000 = physical CPM), other bytes on the two sides.  Every function of the T21 unit with such a literal needs a
#   hand spec with a MAP window on the word.
# --mutate: every source / spec mutant must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd)
SRC=$H/../driver/t21/tx_isp_t21_recovered.c
HD=$H/../tools/ko_emu/hand_t21
guard() {
	python3 - "$1" "$2" <<'PY'
import re, sys
s = open(sys.argv[1]).read(); hd = sys.argv[2]; bad = []
def body(sig):
    if sig not in s: bad.append("missing: " + sig); return ""
    a = s.rindex(sig); return s[a:s.index("\n}\n", a)]
def spec(fn):
    try: return open("%s/%s.spec" % (hd, fn)).read()
    except OSError: return ""
need = {
 "uint32_t sensor_set_mode(uint32_t mode, struct t21_sensor_ctrl_view *param)\n{": (
   "u8 notify_mode = 1;", "notify = core ? info->notify : NULL;",
   "if (!notify || notify(core, 0x200000b, &notify_mode) != 0)", "return isp_printf(1, LC0, \"sensor_set_mode\", notify_mode);",
   "param->active_width = info->width;", "param->active_height = info->height;",
   "param->total_width = sensor->total_width;", "param->total_height = sensor->total_height;",
   "param->min_integration_time = sensor->min_integration_time;",
   "param->max_integration_time = sensor->max_integration_time;",
   "param->integration_time_long_max = sensor->max_integration_time;",
   "param->integration_time_limit = sensor->integration_time_limit;", "param->mode = (u8)mode;",
   "return sensor->integration_time_limit;"),
 "int32_t private_reset_tx_isp_module(uint32_t ": (
   "(volatile uint32_t *)0xb00000c4;", "tx_isp_cpm_change(reg, 0, 0x200000);", "timeout = 500;", "while (!(*reg & 0x100000)) {",
   "private_msleep(2);", "return -1;", "tx_isp_cpm_change(reg, 0x200000, 0x400000);", "tx_isp_cpm_change(reg, 0x400000, 0);"),
}
for sig, lines in need.items():
    b = body(sig)
    for l in lines:
        if b and l not in b: bad.append("%s: missing %r" % (sig.split('(')[0], l))
for f, l in (("sensor_set_mode", "GLOBAL g_ispcore g_ispcore 4 w:0:0x30000000"), ("sensor_set_mode", "CALLS notify:2@2:1="),
             ("sensor_set_mode", "isp_printf:2="), ("sensor_set_mode", "PTRSYM $LC0@1394|LC0"),
             ("private_reset_tx_isp_module", "CALLS private_msleep|msleep:1")):
    if l not in spec(f): bad.append("%s.spec: missing %r" % (f, l))
# harness rule: KSEG1 literals that alias the module image need a MAP window in a hand spec
for m in re.finditer(r'0x[bB]00([0-9a-fA-F]{5})\b', s):
    defs = re.findall(r'^[A-Za-z_][^\n;{}()]*?\b(\w+)\([^;{}]*\)\s*\n\{', s[:m.start()], re.M)
    fn = defs[-1] if defs else "?"
    if not re.search(r'^MAP 0x100%s 4 ' % m.group(1).lower(), spec(fn), re.M):
        bad.append("%s: KSEG1 word 0xb00%s aliases the oracle's module image, no 'MAP 0x100%s 4 ..' in hand_t21/%s.spec"
                   % (fn, m.group(1), m.group(1).lower(), fn))
if bad: print("\n".join(bad)); sys.exit(1)
PY
}
guard "$SRC" "$HD" || { echo "t21_trao_539_check: FAIL"; exit 1; }
echo "t21_trao_539_check: source OK"
[ "$1" = --mutate ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; n=0; k=0
for m in 's/u8 notify_mode = 1;/uint32_t notify_mode = 1;/' 's/LC0, "sensor_set_mode", notify_mode/LC0, notify_mode/' 's/if (!notify || notify(core, 0x200000b/if (notify(core, 0x200000b/' \
	's/param->integration_time_long_max = sensor->max_integration_time;/param->integration_time_long_max = sensor->min_integration_time;/' \
	's/return sensor->integration_time_limit;/return 0;/' 's/timeout = 500;/timeout = 50;/' \
	's/tx_isp_cpm_change(reg, 0x200000, 0x400000);/tx_isp_cpm_change(reg, 0, 0x400000);/' 's/0xb00000c4;/0xb00000c8;/'; do
	n=$((n + 1)); sed "$m" "$SRC" > "$T/src.c"
	if cmp -s "$SRC" "$T/src.c"; then echo "mutant $n did not apply: $m"; exit 1; fi
	if guard "$T/src.c" "$HD" > /dev/null; then echo "mutant $n survived: $m"; exit 1; fi
	k=$((k + 1))
done
for m in 'private_reset_tx_isp_module:/^MAP /d' 'sensor_set_mode:s/^PTRSYM .*//' 'sensor_set_mode:s/isp_printf:2=/isp_printf:1=/'; do
	n=$((n + 1)); rm -rf "$T/hd"; cp -r "$HD" "$T/hd"; f=${m%%:*}
	sed "${m#*:}" "$HD/$f.spec" > "$T/hd/$f.spec"
	if cmp -s "$HD/$f.spec" "$T/hd/$f.spec"; then echo "spec mutant $n did not apply: $m"; exit 1; fi
	if guard "$SRC" "$T/hd" > /dev/null; then echo "spec mutant $n survived: $m"; exit 1; fi
	k=$((k + 1))
done
echo "t21_trao_539_check: $k/$n mutants killed"
