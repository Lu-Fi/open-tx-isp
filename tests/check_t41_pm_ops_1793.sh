#!/bin/sh
# check_t41_pm_ops_1793.sh [driver/t41] [--mutate]   (openimp #1793)
# 1. The tx-isp platform driver carries the stock dev_pm_ops: stock tx-isp-t41.ko (10534b89) tx_isp_driver+0x4c
#    (.data 0x17ec) = tx_isp_pm_ops (.data 0x17fc; +0x8 tx_isp_suspend 0x13230, +0xc tx_isp_resume 0x13168).
#    Without it tisp_suspend_all / tisp_resume_all and the #1568 tpm_cb hooks never run.
# 2. The tpm_cb suspend hooks save {reg, value} pairs over the stock ranges (stock loops of tisp_<b>_pm_suspend;
#    the lifts skipped the first slot, read reg + 4, msca advanced 5 words per pair = the 25716/24648 size print);
#    the WDR hooks key on global_wdr_en[channel] (the lift read the channel number as a pointer).
# 3. With T41_OEM_KO and T41_RECOVERED_NOINL_O (tests/t41_recovered_o.sh --noinline): binary oracles of the
#    get_regsize / suspend / resume hooks of 14 blocks vs stock (tests/t41/oracle_specs_1793, N cases each).
# --mutate: source mutants must fail.
d=${1:-$(dirname "$0")/../driver/t41}
H=$(cd "$(dirname "$0")" && pwd)
t=$d/tx_isp_t41_recovered.c
[ -f "$t" ] || { echo "usage: $0 [driver/t41] [--mutate]" >&2; exit 2; }
fail() { echo "check_t41_pm_ops_1793: $*"; exit 1; }
if [ "$2" = --mutate ]; then
	n=0
	for m in 's/^        \.pm = (const struct dev_pm_ops \*)(const void \*)tx_isp_pm_ops,$//' \
		's/^    BUILD_BUG_ON(offsetof(struct dev_pm_ops, resume) != 0xc);$//' \
		's/t41_pm_dump_regs(save_ptr, 0x2004, 0x203c);/t41_pm_dump_regs(save_ptr, 0x2004, 0x2040);/' \
		's/t41_pm_dump_regs(cursor_addr, 0xf0388, 0xf1110);/t41_pm_dump_regs(cursor_addr, 0xf0388, 0xf110c);/' \
		's/t41_pm_dump_regs(save_ptr, 0x1e038, 0x1e11c);/t41_pm_dump_regs(save_ptr, 0x1e034, 0x1e11c);/' \
		's/^        \*regsize += 288;$/        *regsize += 72;/' \
		's/^    if (t41_wdr_pm_on(channel))$/    if (channel)/'; do
		w=$(mktemp -d)
		sed "$m" "$t" > "$w/tx_isp_t41_recovered.c"
		cmp -s "$t" "$w/tx_isp_t41_recovered.c" && { rm -rf "$w"; fail "mutation did not apply: $m"; }
		if T41_RECOVERED_NOINL_O= sh "$0" "$w" >/dev/null 2>&1; then rm -rf "$w"; fail "mutant not caught: $m"; fi
		rm -rf "$w"; n=$((n + 1))
	done
	echo "check_t41_pm_ops_1793: $n mutants caught"; exit 0
fi
# 1. dev_pm_ops link + layout pins
awk '/^static struct platform_driver regtrace_recovered_platform_driver = \{$/{on=1} on{print} on&&/^\};$/{exit}' "$t" |
	grep -q '^        \.pm = (const struct dev_pm_ops \*)(const void \*)tx_isp_pm_ops,$' || fail "tx_isp_driver.driver.pm is not tx_isp_pm_ops"
for p in 'sizeof(struct dev_pm_ops) > sizeof(tx_isp_pm_ops)' 'offsetof(struct dev_pm_ops, suspend) != 0x8' \
	'offsetof(struct dev_pm_ops, resume) != 0xc'; do
	grep -qF "    BUILD_BUG_ON($p);" "$t" || fail "missing BUILD_BUG_ON($p)"
done
grep -q '^static unsigned char __attribute__((aligned(4))) tx_isp_pm_ops\[92\] = {$' "$t" || fail "tx_isp_pm_ops is not the 92-byte stock block"
# 2. stock save ranges per suspend hook (vendor loops; ranges [start, end))
body() { awk -v f="$1" 'index($0, "int32_t " f "(") == 1 && !/;$/{on=1} on{print} on&&/^}$/{exit}' "$t"; }
chk() { f=$1; shift; b=$(body "$f"); [ -n "$b" ] || fail "$f not found"
	got=$(echo "$b" | sed -n 's/^ *t41_pm_dump_regs([a-z_]*, \([^)]*\));$/\1/p' | tr -d ' ' | tr '\n' ' ')
	[ "$got" = "$* " ] || fail "$f saves [$got], stock [$* ]"; }
chk tisp_blc_pm_suspend 0x2004,0x203c
chk tisp_gib_pm_suspend 0x8000,0x8040
chk tisp_csc_pm_suspend 0xd010,0xd038
chk tisp_tstp_pm_suspend 0x60000,0x600ac
chk tisp_tmo_pm_suspend 0x1e000,0x1e030 0x1e038,0x1e11c
chk tisp_dpc_pm_suspend 0x7000,0x709c 0x71a0,0x7240 0x1d09c,0x1d30c
chk tisp_dmsc_pm_suspend 0xa000,0xa19c 0xa1a0,0xa2f4
chk tisp_msca_pm_suspend 0xf0008,0xf016c 0xf0170,0xf0184 0xf0188,0xf026c 0xf0270,0xf0284 0xf0288,0xf036c 0xf0370,0xf0384 \
	0xf0388,0xf1110 0xf8000,0xf8104
chk tisp_wdr_pm_suspend 0x6000,0x6480
for f in tisp_wdr_pm_get_regsize tisp_wdr_pm_suspend tisp_wdr_pm_resume; do
	body "$f" | grep -q '^    if (t41_wdr_pm_on(channel))$' || fail "$f does not key on global_wdr_en[channel]"
done
body tisp_wdr_pm_get_regsize | grep -q '^        \*regsize += 288;$' || fail "tisp_wdr_pm_get_regsize does not add the stock 288"
awk '/^static inline uint32_t t41_wdr_pm_on\(uint32_t channel\)$/{on=1} on{print} on&&/^}$/{exit}' "$t" |
	grep -q 'global_wdr_en_storage)\[channel\];$' || fail "t41_wdr_pm_on does not read global_wdr_en[channel]"
# 3. binary oracles
o=${T41_RECOVERED_NOINL_O:-}
if [ -n "$T41_OEM_KO" ] && [ -f "$T41_OEM_KO" ] && [ -n "$o" ] && [ -f "$o" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	n=0
	for sp in "$H"/t41/oracle_specs_1793/*.spec; do
		python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T41_OEM_KO" "$o" "$sp" --n "${N:-200}" | tail -1 | grep -q ', 0 mismatches' ||
			fail "oracle mismatch $(basename "$sp")"
		n=$((n + 1))
	done
	echo "check_t41_pm_ops_1793: ok (source + $n hook oracles)"
else
	echo "check_t41_pm_ops_1793: ok (source; oracle SKIP: set T41_OEM_KO and T41_RECOVERED_NOINL_O)"
fi
