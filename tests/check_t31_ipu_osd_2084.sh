#!/bin/sh
# check_t31_ipu_osd_2084.sh [--mutate] [driver/ipu]   (openimp #2084)
# Host model of _ipu_set_osd_chx_route of the T31 kernel-7 IPU driver: for every region of a small frame the programmed
# blend window lies inside the frame, or the call fails and programs no window; a region inside is programmed as before
# (vendor clip at bg - 1).  And the driver has no bind / unbind files (remove frees what an open /dev/ipu uses).
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/ipu}; f=$d/t31_ipu.c; n=check_t31_ipu_osd_2084
[ -f "$f" ] || { echo "$n: $f missing" >&2; exit 2; }
t=$(mktemp -d) || exit 2
trap 'rm -rf "$t"' EXIT
cat > "$t/main.c" <<'M'
int main(void)
{
	static const unsigned int V[] = { 0, 1, 2, 61, 62, 63, 64, 65, 100, 0x7fffffff, 0xffffffc0, 0xffffffff };
	unsigned int c, i, j, k, l, nv = sizeof(V) / sizeof(V[0]), bad = 0, ok = 0;
	struct jz_ipu ipu;

	for (c = 0; c < 4; c++) for (i = 0; i < nv; i++) for (j = 0; j < nv; j++) for (k = 0; k < nv; k++) for (l = 0; l < nv; l++) {
		struct ipu_param p;
		unsigned int *o = &p.osd_ch0_fmt + c * (&p.osd_ch1_fmt - &p.osd_ch0_fmt);
		unsigned int x = V[i], y = V[j], w = V[k], h = V[l], gw, gh, in;
		int rc;

		memset(&p, 0, sizeof(p)); memset(R, 0xee, sizeof(R));
		p.bg_w = 64; p.bg_h = 64; o[0] = HAL_PIXEL_FORMAT_NV12; o[3] = x; o[4] = y; o[5] = w; o[6] = h;
		rc = _ipu_set_osd_chx_route(&ipu, &p, c);
		gw = R[(IPU_OSD_CH0_GS + 4 * c) / 4] >> 16; gh = R[(IPU_OSD_CH0_GS + 4 * c) / 4] & 0xffff;
		in = x < 63 && y < 63 && w && h && w <= 0xffff && h <= 0xffff;
		if (rc) { if (in || R[(IPU_OSD_CH0_GS + 4 * c) / 4] != 0xeeeeeeee) bad++; continue; }
		ok++;
		if (x + gw > 64 || y + gh > 64 || x > 63 || y > 63) bad++;
		if (in && (gw != (x + w < 63 ? w : 63 - x) || gh != (y + h < 63 ? h : 63 - y))) bad++;
	}
	if (bad || !ok) printf("  %u of %u windows wrong\n", bad, 4 * nv * nv * nv * nv);
	return bad || !ok;
}
M
build() {	# $1 = source, $2 = name
	{
		printf '#include <stdio.h>\n#include <string.h>\n#define EINVAL 22\n#define printk(...) ((void)0)\n#define IPU_DEBUG(...) ((void)0)\n'
		grep -oE 'HAL_PIXEL_FORMAT_[A-Za-z0-9_]+' "$1" | sort -u | awk '{print "#define " $1 " " NR + 100}'
		echo 'struct jz_ipu { int x; }; static unsigned int R[0x10000];'
		echo '#define reg_write(i, o, v) (R[(o) / 4] = (v))'
		awk '/^struct ipu_param$/{p=1} p{print} p&&/^};/{exit}' "$d/jz_ipu_v13.h"
		grep -E '^#define[ 	]+IPU_[A-Z0-9_]+[ 	]+0x' "$d/jz_regs_v13.h"
		awk '/^static int _ipu_osd_isrgb/{p=1} p{print} p&&/^}/{exit}' "$1"
		awk '/^static int _ipu_set_osd_chx_route/{p=1} p{print} p&&/^}/{exit}' "$1"
		cat "$t/main.c"
	} > "$t/$2.c"
	${HOSTCC:-cc} -O1 -w -o "$t/$2" "$t/$2.c" || return 2
	timeout 60 "$t/$2" || return 1
	awk '/^static struct platform_driver jz_ipu_driver/{p=1} p{print} p&&/^};/{exit}' "$1" |
		grep -q '\.suppress_bind_attrs = true,' || { echo "  unbind with an open /dev/ipu is possible"; return 1; }
}
build "$f" real || { echo "$n: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$n: ok"; exit 0; }
k=0
for m in 's/posx >= ip->bg_w ||/0 ||/' 's/srcw >= ip->bg_w ||/0 ||/' 's/|| !srcw ||/||/' \
	's/posy >= ip->bg_h ||/0 ||/' 's/srch >= ip->bg_h ||/0 ||/' 's/|| !srch) {/) {/' \
	'/suppress_bind_attrs/d'; do
	k=$((k + 1)); sed "$m" "$f" > "$t/m.c"
	cmp -s "$f" "$t/m.c" && { echo "$n: mutant $k did not apply"; exit 1; }
	build "$t/m.c" "m$k" > /dev/null && { echo "$n: mutant $k survived"; exit 1; }
done
echo "$n: ok ($k mutants die)"
