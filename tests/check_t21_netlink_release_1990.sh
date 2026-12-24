#!/bin/sh
# openimp #1990 (B-10): T21 tisp_netlink_exit releases the kernel netlink socket with netlink_kernel_release (stock
# 0xcc68 uses sock_release: the net reference of netlink_kernel_create is lost per tisp_init / deinit cycle with
# CONFIG_NET_NS).  Source guard; --mutate restores the stock call and must fail.  Beyond vendor (docs/BEYOND_VENDOR.md).
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t21/tx_isp_t21_recovered.c
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
ok() { awk '/^void tisp_netlink_exit\(void\)$/{f=1} f{print} f&&/^}/{exit}' "$1" > "$w/fn.c"
	grep -q '^		netlink_kernel_release(nlsk);$' "$w/fn.c" && ! grep -q 'sock_release(' "$w/fn.c"; }
ok "$SRC" || { echo "FAIL: tisp_netlink_exit does not use netlink_kernel_release"; exit 1; }
echo "check_t21_netlink_release_1990: ok"
if [ "$1" = "--mutate" ]; then
	sed -e 's/^		netlink_kernel_release(nlsk);$/		sock_release(nlsk->sk_socket);/' "$SRC" > "$w/m.c"
	cmp -s "$SRC" "$w/m.c" && { echo "FAIL: mutant did not change the source"; exit 1; }
	if ok "$w/m.c"; then echo "FAIL: mutant (stock sock_release) passes"; exit 1; fi
	echo "check_t21_netlink_release_1990: 1 mutant dies"
fi
