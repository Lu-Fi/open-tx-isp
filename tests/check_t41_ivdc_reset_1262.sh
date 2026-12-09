#!/bin/sh
# openimp #1262 / #1261 (T41, beyond vendor, user OK 2026-12-09): the IVDC reset wait in ivdc_core_ops_init is bounded
# (stock 1.2.5 ko bdcff560 0xcd88..0xcddc spins forever), IVDC 0x5c bit 0 (memory-path value) is cleared before the
# reset, and slake/remove quiesce the IVDC (IRQ mask 0 + bounded block reset + status ack) before the clocks go off.
# openimp #1261 A: load/stream-on progress lines go through t41_note (no unconditional KERN_WARNING flood).
# Host part: t41_ivdc_reset_wait is compiled and run against a fake register file.
# usage: check_t41_ivdc_reset_1262.sh [--mutate] <driver/t41 dir>
MUT=0; [ "$1" = --mutate ] && { MUT=1; shift; }
D=${1:-../driver/t41}; F=$D/tx_isp_t41_recovered.c
chk() {
  python3 -I - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read()
def body(name):
    m = re.search(r'\n[a-z_0-9 *]*\b' + name + r'\([^;{]*\)\s*\{(.*?)\n\}', s, re.S)
    return m.group(1) if m else ''
init = body('ivdc_core_ops_init'); slake = body('ivdc_slake_module'); rm = body('tx_isp_ivdc_remove')
c = [
 ('bounded reset wait', re.search(r'n >= T41_IVDC_RESET_SPINS\)\s*return -ETIMEDOUT;', body('t41_ivdc_reset_wait'))),
 ('init uses bounded wait + -EIO', re.search(r'if \(t41_ivdc_reset_wait\(\(volatile uint32_t \*\)a0\)\) \{.*?return -EIO;', init, re.S)),
 ('init clears 0x5c bit 0 before the reset', re.search(r'\+ 92\) & 1U\)\s*\*\(volatile uint32_t \*\)\(\(char \*\)v0 \+ 92\) = 0;\s*\*\(uint32_t \*\)\(\(char \*\)v0 \+ 0\) = a0;', init)),
 ('quiesce masks IRQs, resets, acks', re.search(r'regs\[0x40 / 4\] = 0;\s*regs\[0\] = 3;\s*ret = t41_ivdc_reset_wait\(regs\);\s*regs\[0x40 / 4\] = 0;[^\n]*\n\s*regs\[0x54 / 4\] = regs\[0x44 / 4\];', body('t41_ivdc_quiesce'))),
 ('init marks the IVDC started', 't41_ivdc_started = true;' in init),
 ('slake quiesces before clock-off', re.search(r't41_ivdc_quiesce\(ivdc, \"slake\"\);.*private_clk_disable_unprepare', slake, re.S)),
 ('remove quiesces', 't41_ivdc_quiesce(ivdc, "remove");' in rm),
 ('#1261 A no unconditional progress flood', not re.search(r'printk\(\s*KERN_WARNING\s*"t41: (mipi-on|ispcore stream (inspect|call|return)|video-link|tisp-load|capture snapshot|streamon )', s)),
]
bad = [n for n, ok in c if not ok]
print("t41_ivdc_reset_1262:", "ok" if not bad else "FAIL " + ",".join(bad))
sys.exit(1 if bad else 0)
PY
}
host() {
  HT=$(mktemp -d)
  python3 -I - "$1" "$HT/w.c" <<'PY' || { rm -rf "$HT"; return 1; }
import re, sys
s = open(sys.argv[1]).read()
m = re.search(r'\nstatic int t41_ivdc_reset_wait\(volatile uint32_t \*regs\)\n\{.*?\n\}\n', s, re.S)
d = re.search(r'#define T41_IVDC_RESET_SPINS [^\n]*', s)
if not m or not d: sys.exit(1)
open(sys.argv[2], 'w').write('#include <stdint.h>\n#include <stdio.h>\n#define ETIMEDOUT 110\nstatic volatile uint32_t fake[0x100];\nstatic unsigned int clear_after, calls;\nstatic void udelay(unsigned int us){(void)us; if (++calls == clear_after) fake[0] &= ~1U;}\n' + d.group(0) + '\n' + m.group(0) + '''
int main(void){
 int r;
 fake[0]=1; clear_after=0; calls=0; r=t41_ivdc_reset_wait(fake);
 if (r != -ETIMEDOUT || calls != T41_IVDC_RESET_SPINS) { printf("stuck reset: r=%d calls=%u\\n", r, calls); return 1; }
 if (fake[0x70/4] != 0x30 || fake[0x88/4] != 0x30) { printf("loop body writes missing\\n"); return 1; }
 fake[0]=1; clear_after=5; calls=0; r=t41_ivdc_reset_wait(fake);
 if (r != 0 || calls != 5) { printf("clearing reset: r=%d calls=%u\\n", r, calls); return 1; }
 fake[0]=0; calls=0; r=t41_ivdc_reset_wait(fake);
 if (r != 0 || calls != 0) { printf("idle: r=%d calls=%u\\n", r, calls); return 1; }
 return 0; }
''')
PY
  ${CC:-cc} -O1 -Wall -Werror "$HT/w.c" -o "$HT/w" && timeout 5 "$HT/w"; r=$?; rm -rf "$HT"; return $r
}
chk "$F" || exit 1
host "$F" || { echo "t41_ivdc_reset_1262: host FAIL"; exit 1; }
echo "t41_ivdc_reset_1262: host ok"
if [ $MUT = 1 ]; then
  T=$(mktemp); sed 's/if (n >= T41_IVDC_RESET_SPINS)/if (0)/' "$F" > "$T"
  if host "$T" >/dev/null 2>&1 || chk "$T" >/dev/null; then echo "t41_ivdc_reset_1262: unbounded mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: unbounded mutation caught"
  T=$(mktemp); sed '/^\tt41_ivdc_quiesce(ivdc, \"slake\");\t\/\* #1261 B, beyond vendor \*\/$/d' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_ivdc_reset_1262: slake mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: slake mutation caught"
fi
