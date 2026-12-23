#!/bin/sh
# check_t41_antiflick_1259.sh [--mutate] [driver/t41]   (Lu-Fi/openimp #1259)
# With the vendor AE (t41_vendor_ae, default) anti-flicker must reach the AE bank like stock tisp_s_antiflick
# (tx-isp-t41.ko md5 10534b89 0x6cd98 -> tisp_ae_api_set_antiflick 0x2b798; get 0x6cd70 -> 0x2b728): the vendor-AE
# branch of tisp_s_antiflick / tisp_g_antiflick comes before the safe-controller return, the AE frame worker applies
# the request (t41_vae_antiflick_poll in t41_vae_calc_process), and t41_vae_antiflick_apply / _read (host build of
# the marked block, tests/t41_antiflick/antiflick_host.c) write / read bank +1952 / +1954 / +1652 and cache +1281.
# Without it the AE ran with no 10 ms floor and every AE comp change (stock start-EV re-seed) dipped to a few lines.
# Full stock-vs-ours run: tools/ko_emu/oracle_t41_antiflick.py (here with T41_OEM_KO + a python with unicorn in
# T41_UC_PY); replay of recorded tisp_ae_tune steps: tools/ko_emu/oracle_t41_ae_tune.py (T41_AE_TUNE_DUMPS).
# --mutate: dropping the poll, the vendor branch or a bank word must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}; t=$(dirname "$0")
f=$d/tx_isp_t41_recovered.c; v=$d/tx_isp_t41_vae.h
[ -f "$f" ] && [ -f "$v" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
fn() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {  # $1 = recovered.c, $2 = vae.h
	s=$(fn "$1" 'int32_t tisp_s_antiflick(uint32_t channel, uintptr_t in_attr)'); g=$(fn "$1" 'int32_t tisp_g_antiflick(uint32_t channel, uintptr_t out_attr)')
	[ -n "$s" ] && [ -n "$g" ] || { echo "check_t41_antiflick_1259: tisp_s/g_antiflick not found"; return 1; }
	for b in "$s" "$g"; do
		echo "$b" | awk '/t41_vendor_ae > 0/{v=NR} /t41_safe_ae_controller <= 0/{c=NR} END{exit !(v && c && v < c)}' ||
			{ echo "check_t41_antiflick_1259: vendor-AE branch missing or after the safe-controller return"; return 1; }
	done
	echo "$s" | grep -q 'WRITE_ONCE(t41_vae_antiflick_pending' || { echo "check_t41_antiflick_1259: set does not queue the request"; return 1; }
	grep -q '^		t41_vae_antiflick_poll(info, cache);' "$2" || { echo "check_t41_antiflick_1259: frame worker does not apply the request"; return 1; }
	awk '/T41-VAE-ANTIFLICK-BEGIN/{p=1;next} /T41-VAE-ANTIFLICK-END/{p=0} p' "$1" > "$W/antiflick_block.inc"
	grep -q t41_vae_antiflick_apply "$W/antiflick_block.inc" || { echo "check_t41_antiflick_1259: marked block not found"; return 1; }
	${CC:-cc} -O1 -Wall -Werror -no-pie -fno-pie -I"$W" -o "$W/h" "$t/t41_antiflick/antiflick_host.c" || return 1
	python3 - "$W/h" <<'PY' || return 1
import struct, subprocess, sys
def run(bank, cache, mode, freq):
    o = subprocess.run([sys.argv[1]], input=bytes(bank) + bytes(cache) + struct.pack("<2I", mode, freq), capture_output=True).stdout
    assert len(o) == 2320 + 1672 + 16, "harness"
    return o[:2320], o[2320:3992], struct.unpack("<4I", o[3992:])
for mode, freq, w1952, w1954, w1652, gm, gf in ((1, 50, 1, 1, 50, 1, 50), (2, 60, 1, 0, 60, 2, 60), (0, 0, 0, 0x5a5a, 0x5a5a5a5a, 0, 0)):
    b, c, r = run(b"\x5a" * 2320, b"\x00" * 1672, mode, freq)
    got = (struct.unpack_from("<H", b, 1952)[0], struct.unpack_from("<H", b, 1954)[0], struct.unpack_from("<I", b, 1652)[0], c[1281], r)
    want = (w1952, w1954, w1652, 1, (1, 0, gm, gf))
    if got != want: sys.exit("check_t41_antiflick_1259: mode %d freq %d: got %s want %s" % (mode, freq, got, want))
PY
	return 0
}
run "$f" "$v" || exit 1
[ -n "${T41_UC_PY:-}" ] || { python3 -c 'import unicorn, elftools' 2>/dev/null && T41_UC_PY=python3; }   # #1831: no silent oracle part
if [ -n "$T41_OEM_KO" ] && [ -n "$T41_UC_PY" ]; then
	"$T41_UC_PY" "$t/../tools/ko_emu/oracle_t41_antiflick.py" "$T41_OEM_KO" "$W/h" || exit 1
	if [ -z "$T41_AE_TUNE_DUMPS" ]; then echo "check_t41_antiflick_1259: ae_tune replay SKIP (set T41_AE_TUNE_DUMPS)"
	else "$T41_UC_PY" "$t/../tools/ko_emu/oracle_t41_ae_tune.py" "$T41_OEM_KO" $T41_AE_TUNE_DUMPS || exit 1; fi
else echo "check_t41_antiflick_1259: oracle SKIP (set T41_OEM_KO and a python3 with unicorn + pyelftools)"
fi
echo "check_t41_antiflick_1259: ok (vendor-AE anti-flicker queued by set, applied by the frame worker, bank/cache words as stock)"
[ $mut = 1 ] || exit 0
for m in "v:s/^		t41_vae_antiflick_poll(info, cache);.*//" \
	 "f:s/WRITE_ONCE(t41_vae_antiflick_pending,/WRITE_ONCE(t41_ae_antiflicker_request,/" \
	 "f:s/		\*(u16 \*)(void \*)(bank + 1954) = mode == 2 ? 0 : 1;/		(void)0;/" \
	 "f:s/	cache\[1281\] = 1;/	(void)cache;/"; do
	w=${m%%:*}; e=${m#*:}; cp "$f" "$W/f.c"; cp "$v" "$W/v.h"
	[ $w = v ] && sed "$e" "$v" > "$W/v.h" || sed "$e" "$f" > "$W/f.c"
	cmp -s "$W/f.c" "$f" && cmp -s "$W/v.h" "$v" && { echo "check_t41_antiflick_1259: mutation did not apply: $m"; exit 1; }
	run "$W/f.c" "$W/v.h" >/dev/null 2>&1 && { echo "check_t41_antiflick_1259: mutation not caught: $m"; exit 1; }
done
echo "check_t41_antiflick_1259: 4 mutations caught"
