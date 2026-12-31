#!/bin/sh
# check_t23_pad_free_2681.sh [driver] [--mutate]   (openimp #2681)
# T23 tx_isp_subdev_deinit frees both pad arrays of tx_isp_subdev_init (stock tx-isp-t23.ko 0x1296c..0x12998), once, also
# when another remove path freed them before. Host run of the two driver functions. Before, the frame source (fast start)
# lost its array at every unload.
d=${1:-$(dirname "$0")/../driver}; n=check_t23_pad_free_2681; f=$d/t23/tx_isp_t23_core.c
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
if [ "$2" = --mutate ]; then
	sh "$0" "$d" >/dev/null 2>&1 || { echo "$n: unmutated source fails"; exit 1; }
	c=0; mkdir "$w/t23"
	for m in 's/^    regtrace_t23_release_subdev_pads_safe((unsigned char \*)sd);$//' 's/^    private_kfree(inpads);$//' 's/^    pads->outpads = NULL;$//'; do
		c=$((c + 1)); sed "$m" "$f" > "$w/t23/tx_isp_t23_core.c"
		cmp -s "$f" "$w/t23/tx_isp_t23_core.c" && { echo "$n: mutant $c does not apply"; exit 1; }
		sh "$0" "$w" >/dev/null 2>&1 && { echo "$n: mutant $c not caught"; exit 1; }
	done
	echo "$n: $c mutants caught"; exit 0
fi
{
	cat <<'C'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define REGTRACE_TX_ISP_MODULE_OUTPAD_COUNT_OFFSET 0xc8
#define REGTRACE_TX_ISP_SUBDEV_OPS_OFFSET 0xc4
struct tx_isp_subdev; struct module;
static void *freed[8]; static int nfreed;
static struct tx_isp_subdev *regtrace_t23_sensor_sd;
static void private_kfree(void *p) { if (p) freed[nfreed++ & 7] = p; }
static void t23_fs_sensor_going(void) { }
static void tx_isp_t23_sinfo_sensor_unbound(void *sd, struct module *o) { (void)sd; (void)o; }
C
	awk '/^struct t23_subdev_pad_state \{/{on=1} on{print} on&&/^}/{exit}' "$f"
	awk '/^static void regtrace_t23_release_subdev_pads_safe\(unsigned char \*sd\)$/{on=1} on{print} on&&/^}/{exit}' "$f"
	awk '/^int32_t tx_isp_subdev_deinit\(struct tx_isp_subdev \*sd\)$/{on=1} on{print} on&&/^}/{exit}' "$f"
	cat <<'C'
int main(void)
{
	static union { struct t23_subdev_pad_state p; unsigned char b[0x200]; } sd;
	int out, in, bad = 0;

	bad |= tx_isp_subdev_deinit(NULL) != 0;
	sd.p.outpads = &out; sd.p.inpads = &in; sd.p.num_outpads = 3; sd.p.num_inpads = 1;
	tx_isp_subdev_deinit((void *)&sd);
	bad |= nfreed != 2 || freed[0] != &out || freed[1] != &in || sd.p.num_outpads || sd.p.num_inpads;
	tx_isp_subdev_deinit((void *)&sd);
	bad |= nfreed != 2;
	printf("%d arrays freed\n", nfreed);
	return bad;
}
C
} > "$w/t.c"
${HOSTCC:-cc} -O1 -w -o "$w/t" "$w/t.c" || { echo "$n: host build"; exit 1; }
out=$("$w/t") || { echo "$n: FAIL: the pad arrays of a sub device are not freed once at deinit ($out)"; exit 1; }
echo "$n: OK ($out)"
