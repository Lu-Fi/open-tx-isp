#!/bin/sh
# check_t31_auto_init_2609.sh [--mutate] [driver/t31]   (openimp #2609)
# Host run of the one-time tuning auto-init of isp_core_tunning_unlocked_ioctl: a caller that waited for the lock while
# another one did the init (and the core went off again since) must not enable the tuning a second time.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
f=${1:-$(dirname "$0")/../driver/t31}/tx_isp_tuning.c; n=check_t31_auto_init_2609
[ -f "$f" ] || { echo "$n: $f missing" >&2; exit 2; }
t=$(mktemp -d) || exit 2
trap 'rm -rf "$t"' EXIT
run() {	# $1 = source
	{
		cat <<'C'
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#define ENOMEM 12
#define pr_info(...) ((void)0)
#define pr_err(...) ((void)0)
#define DEFINE_MUTEX(x) int x
static struct tx_isp_dev { void *tuning_data; int tuning_enabled; } isp, *ourISPdev = &isp;
static int waits, inits, locked;
static void other(void);
static void mutex_lock(int *l) { (void)l; if (waits) { waits = 0; other(); } locked++; }
static void mutex_unlock(int *l) { (void)l; locked--; }
static void *isp_core_tuning_init(void *d) { (void)d; inits++; return &isp; }
static int call(struct tx_isp_dev *dev, uint8_t magic)
{
    static bool auto_init_done = false;
    static DEFINE_MUTEX(auto_init_lock);

C
		awk '/^    if \(magic == 0x56 && .*!auto_init_done\) \{/{p=1} p{print} p&&/^    }/{exit}' "$1"
		cat <<'C'
    return 0;
}
static void other(void) { call(&isp, 0x56); isp.tuning_enabled = 0; /* and the core is off again */ }
int main(void)
{
	waits = 1;
	if (call(&isp, 0x56) || isp.tuning_enabled || inits != 1 || locked) { printf("second first caller: enabled %d inits %d\n", isp.tuning_enabled, inits); return 1; }
	return 0;
}
C
	} > "$t/t.c"
	grep -q auto_init_lock\) "$t/t.c" && ${HOSTCC:-cc} -O1 -w -o "$t/t" "$t/t.c" && timeout 10 "$t/t"
}
run "$f" || { echo "$n: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$n: ok"; exit 0; }
k=0
for m in 's/^        if (!auto_init_done)  .*/        if (1)/' 's/^        auto_init_done = true;$//' 's/^        if (!dev->tuning_data) {$/        if (1) {/'; do
	k=$((k + 1)); sed "$m" "$f" > "$t/m.c"
	cmp -s "$f" "$t/m.c" && { echo "$n: mutant $k did not apply"; exit 1; }
	run "$t/m.c" > /dev/null 2>&1 && { echo "$n: mutant $k survived"; exit 1; }
done
echo "$n: ok ($k mutants die)"
