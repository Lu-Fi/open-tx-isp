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
 ('init uses bounded wait + -EIO', re.search(r'if \(t41_ivdc_reset_finish\(\(volatile uint32_t \*\)regs\)\) \{.*?return -EIO;', init, re.S)),
 ('init clears 0x5c bit 0 before the reset', re.search(r'if \(regs->mode & 1U\)\s*regs->mode = 0;\s*regs->reset = 1;', init)),
 ('quiesce masks IRQs, resets, acks', re.search(r'regs\[0x40 / 4\] = 0;\s*regs\[0\] = 3;\s*ret = t41_ivdc_reset_finish\(regs\);\s*regs\[0x40 / 4\] = 0;[^\n]*\n\s*regs\[0x54 / 4\] = regs\[0x44 / 4\];', body('t41_ivdc_quiesce'))),
 ('init marks the IVDC started', 't41_ivdc_started = true;' in init),
 ('slake quiesces before clock-off', re.search(r't41_ivdc_quiesce\(ivdc, \"slake\"\);.*private_clk_disable_unprepare', slake, re.S)),
 ('remove quiesces', 't41_ivdc_quiesce(ivdc, "remove");' in rm),
 ('quiesce gated on started + state != 1', re.search(r'!t41_ivdc_started \|\| \*\(uint32_t \*\)\(\(char \*\)priv \+ 0x1b0\) == 1', body('t41_ivdc_quiesce'))),
 ('remove quiesces before deinit/kfree', re.search(r't41_ivdc_quiesce\(ivdc, "remove"\);.*(tx_isp_subdev_deinit|private_kfree)', rm, re.S)),
 ('R1 ISR returns early on NULL priv/regs', re.search(r'->priv;.*?\(uintptr_t\)ivdc - 1 >= 0xfffff000UL \|\| !ivdc->regs\)\s*return 1;', body('ivdc_core_interrupt_service_routine'), re.S)),
 ('R1 probe masks/acks after subdev_init', 't41_ivdc_probe_quiet(ivdc_dev);' in body('tx_isp_ivdc_probe') and re.search(r'regs\[0x40 / 4\] = 0;\s*regs\[0x54 / 4\] = regs\[0x44 / 4\];', body('t41_ivdc_probe_quiet'))),
 ('#1338 no unbounded reset re-check after the bounded wait', not re.search(r'reset_loop|while \([^)]*reset|->reset_lo\s*=|->reset_hi\s*=|reset_hi\)\)\s*=', init) and re.search(r'return -EIO;\s*\}\s*/\* #1338[^\n]*\n\s*isp_printf\(1, t41_1139_210, direct_mode\);', init)),
 ('R2 -EIO path marks started', re.search(r't41_ivdc_started = true;[^\n]*\n\s*return -EIO;', init)),
 ('R3 slake disables the IRQ before the quiesce', re.search(r'isd->irqdev\.disable_irq\(&isd->irqdev, 0\);.*t41_ivdc_quiesce\(ivdc, \"slake\"\)', slake, re.S)),
 ('N3 note gate knows returned=/err=/error=', all(k in body("t41_note_is_error") for k in ("t41n_ret_n", "t41n_err", "t41n_error"))),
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
f = re.search(r'\nstatic int t41_ivdc_reset_finish\(volatile uint32_t \*regs\)\n\{.*?\n\}\n', s, re.S)
b = re.search(r'#define T41_SRBC_IVDC_RST[^\n]*', s)
g = re.search(r'\nstatic void t41_srbc_change\(volatile uint32_t \*srbc, uint32_t clear, uint32_t set\)\n\{.*?\n\}\n', s, re.S)	# openimp #2609
p = re.search(r'\nint32_t private_reset_tx_isp_module\(uint32_t skip\)\n\{.*?\n\}\n', s, re.S)
if not m or not d or not f or not b or not p: print('t41_ivdc_reset_1262: function missing'); sys.exit(1)
if not g or re.search(r'^\s*\*(srbc|reset_reg)\s*[|&]?=[^=]', f.group(0) + p.group(0), re.M): print('t41_ivdc_reset_1262: CPM SRBC changed outside t41_srbc_change'); sys.exit(1)
open(sys.argv[2], 'w').write('#include <stdint.h>\n#include <stdio.h>\n#define ETIMEDOUT 110\nstatic volatile uint32_t fake[0x100];\nstatic unsigned int clear_after, calls;\nstatic void udelay(unsigned int us){(void)us; if (++calls == clear_after) fake[0] &= ~1U;}\n' + d.group(0) + '\n' + m.group(0) + '''
#define KERN_WARNING
#define printk(...) do { } while (0)
static volatile uint32_t cpm_srbc; static int cures, pulses;
/* another driver flips its bit 3 right before and after the interrupts are off */
static int locked, t41_srbc_lock, reset_polls; static uint32_t other;
#define foreign() (other ^= 8, cpm_srbc ^= 8)
#define spin_lock_irqsave(l, f) (foreign(), (void)(l), (f) = 1, locked++)
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f), locked--, foreign())
static void private_msleep(unsigned int ms){ if (ms == 2 && ++reset_polls == 3) cpm_srbc |= 0x100000U; if (ms == 1 && cpm_srbc == (0x80000U | 0x100U)) { pulses++; if (cures) { fake[0] = 0x100; clear_after = calls + 3; } } }
''' + b.group(0) + g.group(0) + (f.group(0) + p.group(0)).replace('0xb00000c4U', '&cpm_srbc') + '''
int main(void){
 int r;
 fake[0]=1; clear_after=0; calls=0; r=t41_ivdc_reset_wait(fake);
 if (r != -ETIMEDOUT || calls != T41_IVDC_RESET_SPINS) { printf("stuck reset: r=%d calls=%u\\n", r, calls); return 1; }
 if (fake[0x70/4] != 0x30 || fake[0x88/4] != 0x30) { printf("loop body writes missing\\n"); return 1; }
 fake[0]=1; clear_after=5; calls=0; r=t41_ivdc_reset_wait(fake);
 if (r != 0 || calls != 5) { printf("clearing reset: r=%d calls=%u\\n", r, calls); return 1; }
 fake[0]=0; calls=0; r=t41_ivdc_reset_wait(fake);
 if (r != 0 || calls != 0) { printf("idle: r=%d calls=%u\\n", r, calls); return 1; }
 cpm_srbc=0x100; fake[0]=1; clear_after=5; calls=0; r=t41_ivdc_reset_finish(fake);
 if (r != 0 || pulses) { printf("good reset: r=%d pulses=%d\\n", r, pulses); return 1; }
 fake[0]=1; clear_after=0; calls=0; cures=1; r=t41_ivdc_reset_finish(fake);	/* stuck until the CPM pulse (#2597 lab) */
 if (r != 0 || pulses != 1 || cpm_srbc != 0x100 || other || locked || fake[0] || calls != T41_IVDC_RESET_SPINS + 3) { printf("stuck, CPM reset: r=%d pulses=%d srbc=%#x calls=%u\\n", r, pulses, cpm_srbc, calls); return 1; }
 fake[0]=1; clear_after=0; calls=0; cures=0; pulses=0; r=t41_ivdc_reset_finish(fake);
 if (r != -ETIMEDOUT || pulses != 1 || cpm_srbc != 0x100) { printf("dead block: r=%d pulses=%d\\n", r, pulses); return 1; }
 cpm_srbc=0x40; other=0; reset_polls=0;	/* stop request, ack, reset pulse: every write keeps the foreign bits */
 if (private_reset_tx_isp_module(1) || cpm_srbc != 0x40) { printf("skip\\n"); return 1; }
 if (private_reset_tx_isp_module(0) || reset_polls != 3 || cpm_srbc != (0x100040U | other) || locked) { printf("isp reset: srbc=%#x other=%#x polls=%d\\n", cpm_srbc, other, reset_polls); return 1; }
 cpm_srbc=0x40; other=0; reset_polls=1000;
 if (private_reset_tx_isp_module(0) != -1 || cpm_srbc != (0x200040U | other)) { printf("isp reset timeout: srbc=%#x\\n", cpm_srbc); return 1; }
 return 0; }
''')
PY
  ${CC:-cc} -O1 -Wall -Werror "$HT/w.c" -o "$HT/w" && timeout 5 "$HT/w"; r=$?; rm -rf "$HT"; return $r
}
host2() {
  HT=$(mktemp -d)
  python3 -I - "$1" "$HT/n.c" <<'PY' || { rm -rf "$HT"; return 1; }
import re, sys
s = open(sys.argv[1]).read()
m = re.search(r'\nstatic noinline int t41_num_nonzero\(.*?\n\}\n.*?static noinline int t41_note_is_error\(const char \*s\)\n\{.*?\n\}\n', s, re.S)
if not m: sys.exit(1)
open(sys.argv[2], 'w').write('#include <string.h>\n#include <stdio.h>\n#define noinline\n#define __attribute__(x)\n#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))\n' + m.group(0) + '''
static int bad;
static void t(const char *s, int want){ if (t41_note_is_error(s) != want) { printf("note_is_error(\\"%s\\") != %d\\n", s, want); bad = 1; } }
int main(void){
 t("t41: x ret=0\\n",0); t("t41: x ret=0x0\\n",0); t("t41: x ret=0x00 y\\n",0); t("t41: x ret=-5\\n",1); t("t41: x ret=0x10\\n",1);
 t("t41: x ret=12\\n",1); t("t41: x fail=0\\n",0); t("t41: x fail=3\\n",1);
 t("t41: tisp-load read offset=0 requested=4 returned=-5\\n",1); t("t41: tisp-load read offset=0 requested=4 returned=0\\n",1);
 t("t41: tisp-load read offset=0 requested=4096 returned=4096\\n",0);
 t("t41: sensor-register VIN returned -22 vin=x\\n",1); t("t41: sensor-register VIN returned 0 vin=x\\n",0);
 t("t41: sensor-register VIN returned -515 vin=x\\n",0);
 t("t41: csi err=0x4\\n",1); t("t41: csi err=0\\n",0); t("t41: isp error=2\\n",1); t("t41: isp error=0\\n",0); t("t41: plain\\n",0);
 return bad; }
''')
PY
  ${CC:-cc} -O1 -Wall -Werror "$HT/n.c" -o "$HT/n" && timeout 5 "$HT/n"; r=$?; rm -rf "$HT"; return $r
}
chk "$F" || exit 1
host "$F" || { echo "t41_ivdc_reset_1262: host FAIL"; exit 1; }
echo "t41_ivdc_reset_1262: host ok"
host2 "$F" || { echo "t41_ivdc_reset_1262: note_is_error host FAIL"; exit 1; }
echo "t41_ivdc_reset_1262: note_is_error host ok"
if [ $MUT = 1 ]; then
  T=$(mktemp); sed 's/if (n >= T41_IVDC_RESET_SPINS)/if (0)/' "$F" > "$T"
  if host "$T" >/dev/null 2>&1 || chk "$T" >/dev/null; then echo "t41_ivdc_reset_1262: unbounded mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: unbounded mutation caught"
  T=$(mktemp); sed '/^\tt41_ivdc_quiesce(ivdc, \"slake\");/d' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_ivdc_reset_1262: slake mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: slake mutation caught"
  T=$(mktemp); sed 's/!t41_ivdc_started || //' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_ivdc_reset_1262: started-gate mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: started-gate mutation caught"
  T=$(mktemp); sed 's/^[ \t]*t41_ivdc_started = true;\t\/\* #1318 R2.*$//' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_ivdc_reset_1262: R2 mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: R2 mutation caught"
  T=$(mktemp); sed 's/^\(\s*\)if ((uintptr_t)ivdc - 1 >= 0xfffff000UL ||/\1if (0 ||/' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_ivdc_reset_1262: ISR guard mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: ISR guard mutation caught"
  T=$(mktemp); sed 's/isd->irqdev.disable_irq(&isd->irqdev, 0);//' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_ivdc_reset_1262: R3 mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: R3 mutation caught"
  T=$(mktemp); sed 's/T41N_S(t41n_ret_n, "returned=")/T41N_S(t41n_ret_n, "returnedX=")/' "$F" > "$T"
  if host2 "$T" >/dev/null 2>&1; then echo "t41_ivdc_reset_1262: note_is_error mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: note_is_error mutation caught"
  T=$(mktemp); sed 's|^\(\s*\)/\* #1338: the bounded wait saw the reset clear.*$|\1/* #1338 */ while (regs->reset \& 1U) { regs->reset_lo = 0x30; ((volatile struct t41_ivdc_init_regs *)ivdc->regs)->reset_hi = 0x30; }|' "$F" > "$T"
  cmp -s "$F" "$T" && { echo "t41_ivdc_reset_1262: #1338 re-spin mutation did not apply"; rm -f "$T"; exit 1; }
  if chk "$T" >/dev/null; then echo "t41_ivdc_reset_1262: #1338 re-spin mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_ivdc_reset_1262: #1338 re-spin mutation caught"
  # the CPM reset after a stuck block reset: no pulse, pulse never released, no second reset, wrong bit
  for m in 's/^\tt41_srbc_change(srbc, 0, T41_SRBC_IVDC_RST);//' 's/^\tt41_srbc_change(srbc, T41_SRBC_IVDC_RST, 0);//' '/^\tt41_srbc_change(srbc, T41_SRBC_IVDC_RST, 0);/{n;d}' 's/^\tspin_lock_irqsave(&t41_srbc_lock, flags);/\tflags = 0;/' \
    's/^\tt41_srbc_change(reset_reg, 0, 0x00200000U);//' 's/^\t\t\tt41_srbc_change(reset_reg, 0x00200000U, 0x00400000U);/\t\t\tt41_srbc_change(reset_reg, 0, 0x00400000U);/' 's/^\t\t\tt41_srbc_change(reset_reg, 0x00400000U, 0);//' 's/^\(#define T41_SRBC_IVDC_RST.*\)19)/\118)/'; do
    T=$(mktemp); sed "$m" "$F" > "$T"
    cmp -s "$F" "$T" && { echo "t41_ivdc_reset_1262: CPM mutation did not apply: $m"; rm -f "$T"; exit 1; }
    if host "$T" >/dev/null 2>&1; then echo "t41_ivdc_reset_1262: CPM mutation NOT caught: $m"; rm -f "$T"; exit 1; fi
    rm -f "$T"
  done; echo "t41_ivdc_reset_1262: 7 CPM reset mutations caught"
fi
