#!/bin/sh
# check_t23_dqbuf_signal_1485.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#1485, beyond vendor, user OK 2026-12-15)
# t23_vfc_dqbuf must leave its wait loop on -ERESTARTSYS (pending signal) and return it, not loop again.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t23}
[ -f "$d/tx_isp_t23_core.c" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
F=check_t23_dqbuf_signal_1485
run() {
	fn=$(awk '/^static __always_inline long t23_vfc_dqbuf\(/{on=1} on{print} on&&/^}/{exit}' "$1/tx_isp_t23_core.c")
	fail=0
	# the wait result is tested for -ERESTARTSYS with a break right after, before the streaming re-read
	echo "$fn" | awk '/private_wait_event_interruptible/{w=1} w&&/^[ \t]*if \(err == -ERESTARTSYS\)$/{r=NR; getline; if ($0 ~ /break;/) b=1}
		/streaming = FC32\(chan, 0x230\);/&&w{s=NR} END{exit !(w&&b&&r&&s&&r<s)}' \
		|| { echo "$F: -ERESTARTSYS does not end the wait loop"; fail=1; }
	echo "$fn" | grep -q 'err != -ERESTARTSYS && err != 0' && { echo "$F: vendor retry condition present"; fail=1; }
	echo "$fn" | grep -q 'if (err < 0)' || { echo "$F: error not returned after the loop"; fail=1; }
	return $fail
}
if [ $mut -eq 0 ]; then
	run "$d" && echo "$F: OK"; exit $?
fi
run "$d" || { echo "$F: base already fails"; exit 1; }
t=$(mktemp -d) || exit 2; trap 'rm -rf "$t"' EXIT; bad=0
m() {
	rm -rf "$t/d"; mkdir "$t/d"; cp "$d"/tx_isp_t23_core.c "$t/d/"; sed -i "$2" "$t/d/tx_isp_t23_core.c"
	if run "$t/d" >/dev/null 2>&1; then echo "$F: mutation '$1' NOT caught"; bad=1; else echo "$F: mutation '$1' caught"; fi
}
m vendor-retry 's/if (err == -ERESTARTSYS)$/if (err == -ERESTARTSYS \&\& 0)/' 
m no-break '/if (err == -ERESTARTSYS)$/{n;s/break;/(void)0;/}'
m return-lost 's/if (err < 0)$/if (err < -100000)/'
m old-form 's/if (err != 0) {/if (err != -ERESTARTSYS \&\& err != 0) {/'
[ $bad -eq 0 ] && echo "$F: mutations OK"; exit $bad
