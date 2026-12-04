#!/bin/sh
# check_t41_lc_1144.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1144)
# The lift mapped each per-object stock $LCnn of tx-isp-t41.ko (md5 4bf4e6fb) to one global LCnn table, also for
# references outside isp_printf.  Spot checks that the compiled users carry the stock strings:
#   tisp_comn_param_array_get 0x... snprintf(st_tisp_com_par, 16/64, "%s", "t41")   (global LC1 = an error text)
#   tx_isp_vin_probe          mutex name "&vin->mlock";  tx_isp_set_ae_algo_open waitqueue name "&x->wait"
#   tx_isp_vin_{resume,suspend}_module sensor loop: isp_printf(1, "[%s %d] %s\n", func, 713/683, sensor name)
#     (stock 0x5aa8 / 0x5c0c pass the sensor name at sp+16) and "Enter the resume" with line 712 / 682.
# --mutate: three reverted sites must fail the check.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}; f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
run() {
	python3 - "$1" <<'PY'
import re, sys
s = open(sys.argv[1]).read(); bad = []
S = {m.group(1): m.group(2) for m in re.finditer(r'static const char (t41_1144_\d+)\[\][^=]*= "((?:[^"\\]|\\.)*)";', s)}
def name(v): return next((k for k, x in S.items() if x == v), 'NONE')
def body(fn):
    m = re.search(r'^\S[^\n;]*\b%s\([^;{]*\)\s*\n\{(.*?)\n\}' % fn, s, re.S | re.M); return m.group(1) if m else ''
chk = [('tisp_comn_param_array_get', r'st_tisp_com_par, 16, "%s", .*?\b' + name('t41') + r'\b'),
       ('tisp_comn_param_array_get', r'st_tisp_com_par, 64, "%s", .*?\b' + name('t41') + r'\b'),
       ('tx_isp_vin_probe', r'private_raw_mutex_init\)\(\(uintptr_t\)(?:s0 \+ 288|&vin->mlock), (?:\(uintptr_t\))?' + name('&vin->mlock') + r', 0\)'),
       ('tx_isp_set_ae_algo_open_isra_23', r'\(const char \*\)\(uintptr_t\)' + name('&x->wait')),
       ('tx_isp_vin_resume_module', r'isp_printf\(0, t41_1139_10, s7, 712\)'),
       ('tx_isp_vin_resume_module', r'isp_printf\(1, \(const char \*\)s6, \(const char \*\)s7, 713, \*\(uint32_t \*\)'),
       ('tx_isp_vin_suspend_module', r'isp_printf\(0, t41_1139_10, s6, 682\)'),
       ('tx_isp_vin_suspend_module', r'isp_printf\(1, \(const char \*\)s5, \(const char \*\)s6, 683, \*\(uint32_t \*\)')]
for fn, p in chk:
    if 'NONE' in p or not re.search(p, body(fn)): bad.append('%s: missing %s' % (fn, p[:70]))
print('\n'.join(bad)); sys.exit(1 if bad else 0)
PY
}
out=$(run "$f") || { echo "check_t41_lc_1144: failures:"; echo "$out"; exit 1; }
echo "check_t41_lc_1144: ok (#1144 stock per-object strings at the compiled non-printf users, vin loop prints)"
[ $mut = 1 ] || exit 0
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT; n=0
for m in 's7, 712)|s7, 0)' '683, \*(uint32_t \*)(uintptr_t)(\*(uint32_t \*)((char \*)(uintptr_t)s0 + 776)))|683)' 'st_tisp_com_par, 16, "%s", ({ uintptr_t __regtrace_cstr = (uintptr_t)((const char \*)(uintptr_t)t41_1144_|st_tisp_com_par, 16, "%s", ({ uintptr_t __regtrace_cstr = (uintptr_t)((const char \*)(uintptr_t)t41_1144_9'; do
	n=$((n + 1)); sed "s|$m|" "$f" > "$tmp/t.c" || { echo "check_t41_lc_1144: mutation $n sed error"; exit 1; }
	cmp -s "$f" "$tmp/t.c" && { echo "check_t41_lc_1144: mutation $n did not apply"; exit 1; }
	run "$tmp/t.c" >/dev/null && { echo "check_t41_lc_1144: mutation $n not detected"; exit 1; }
done
echo "check_t41_lc_1144: --mutate ok ($n mutations detected)"
