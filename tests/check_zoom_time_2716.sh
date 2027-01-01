#!/bin/sh
# check_zoom_time_2716.sh [--mutate] [driver]   (openimp #2716)
# T32 / T33 / T41: an auto zoom (or front crop) window the scaler has no time to enlarge is refused, for a new window, a
# new format and a new frame rate; the limits against the windows measured on cameras.  Real driver functions.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
n=check_zoom_time_2716
H=$(cd "$(dirname "$0")" && pwd); D=$(cd "${1:-$H/../driver}" && pwd) || exit 2
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" '!p && index($0, n) == 1 {p=1; b=""} p==1{b = b $0 "\n"; if (/;$/) p=0; if (/^{/) {printf "%s", b; p=2; next}} p==2{print} p==2&&/^}/{exit}' "$1"; }
has() { fn "$1" "$2" | tr -d '\n\t ' | grep -qF "$3" || { echo "$n: $2...): no $3"; return 1; }; }
check() {	# $1 = driver tree
	c=$1/t32/tx_isp_t32_core.c; f=$1/t32/tx_isp_t32_fs.c; t=$1/t32/tx_isp_t32_tunctl.c; g=$1/t41/tx_isp_t41_recovered.c; r=0
	[ -r "$1/common/tx_isp_zoom_time.h" ] || { echo "$n: no clock budget"; return 1; }
	mkdir -p "$W/b/tests" "$W/b/driver/common"; cp "$1/common/tx_isp_zoom_time.h" "$W/b/driver/common/"; cp "$H/zoom_time_2716_host.c" "$W/b/tests/"
	{ fn "$c" 'bool t32_core_zoom_time_ok('; for p in 'static void t32_fs_fmt_attr(' 'static bool t32_fs_zoom_ok(' 'bool t32_fs_zoom_req_ok(' \
		'bool t32_fs_zoom_time_ok(' 'static bool t32_fs_zoom_fmt_ok('; do fn "$f" "$p"; done; } > "$W/b/tests/body.inc"
	for v in "" -DTX_ISP_T33; do
		${CC:-cc} -O1 -w $v -o "$W/h" "$W/b/tests/zoom_time_2716_host.c" 2>/dev/null || { echo "$n: host build failed $v"; return 1; }
		"$W/h" || r=1
	done
	for p in 'static bool t41_msca_zooms_ok(' 'static bool t41_msca_fmt_zoom_ok('; do fn "$g" "$p"; done |
		sed 's/(const unsigned char \*)(uintptr_t)\*(uint32_t \*)(void \*)g_ispcore/G_ISPCORE/; s/(uintptr_t)\*(const uint32_t \*)(const void \*)(core + 308 + 52)/attr_/' > "$W/b/tests/body.inc"
	${CC:-cc} -O1 -w -DT41 -o "$W/h" "$W/b/tests/zoom_time_2716_host.c" 2>/dev/null || { echo "$n: host build failed T41"; return 1; }
	"$W/h" || r=1
	# the places that ask
	has "$t" 'int t32_tx_os_tisp_s_autozoom_control(' 'if(!ch&&!t32_fs_zoom_req_ok(buf))' || r=1
	has "$f" 'static int t32_fs_remote_event(' 'if(!t32_fs_zoom_fmt_ok(ch,data))return-EINVAL;' || r=1
	has "$c" 'static long t32_m0_ioctl(' 't32_sensor_fps_set(vi,v);ret=-EINVAL;' || r=1
	has "$c" 'static long t32_m0_ioctl(' 'if(!ret&&!t32_fs_zoom_time_ok())' || r=1
	has "$g" 'static int t41_tuning_autozoom(' '||!t41_msca_zooms_ok(req,0,NULL))return-EINVAL;' || r=1
	has "$g" 'static bool t41_core_fmt_fits(' '&&t41_msca_fmt_zoom_ok(ch,f,' || r=1
	has "$g" 'static int t41_tuning_sensor_fps_set(' 'if(!t41_msca_zooms_ok(NULL,0,NULL)){' || r=1
	has "$g" 'int tisp_deinit(' 'memset(t41_msca_zoom_req,0,sizeof(t41_msca_zoom_req));' || r=1
	return $r
}
check "$D" || exit 1
if [ $mut = 1 ]; then
	k=0; t_=0; mkdir -p "$W/m/common" "$W/m/t32" "$W/m/t41"
	m() {	# $1 = file, $2 = sed
		t_=$((t_ + 1)); cp "$D/common/tx_isp_zoom_time.h" "$W/m/common/"; cp "$D"/t32/tx_isp_t32_core.c "$D"/t32/tx_isp_t32_fs.c "$D"/t32/tx_isp_t32_tunctl.c "$W/m/t32/"
		cp "$D/t41/tx_isp_t41_recovered.c" "$W/m/t41/"; sed -i "$2" "$W/m/$1"
		cmp -s "$D/$1" "$W/m/$1" && { echo "$n: mutant $t_ changes nothing: $2"; return; }
		if check "$W/m" > /dev/null 2>&1; then echo "$n: mutant $t_ survived: $2"; else k=$((k + 1)); fi
	}
	z=common/tx_isp_zoom_time.h
	m $z 's/in_w \/ 2 + 400/in_w \/ 2 + 200/'
	m $z 's/in_w + 280/in_w/'
	m $z 's/in_w + 120/in_w - 100/'
	m $z 's/in_w + out_w \/ 2 + 60/in_w/'
	m $z 's/return a > b ? a : b;/return a;/'
	m $z 's/num \* vts \/ den/num * 1000 \/ den/'
	m $z 's/out_h \* need <= /win_h * need <= /'
	m $z 's/out_h <= win_h || //'
	m $z 's/ || !line)/)/'
	m t32/tx_isp_t32_fs.c 's/z\[ch\] == 1 ? z\[12 + ch\] : a\[12\]/z[0] == 1 ? z[12] : a[12]/'
	m t32/tx_isp_t32_fs.c 's/z\[ch\] == 1 ? z\[12 + ch\] : a\[12\]/z[ch] == 1 ? z[12 + ch] : in_h/'
	m t32/tx_isp_t32_fs.c 's/if ((fchan\[ch\].nbufs || fchan\[ch\].streaming) && /if (/'
	m t32/tx_isp_t32_fs.c 's/if (!t32_fs_zoom_fmt_ok(ch, data))/if (0)/'
	m t32/tx_isp_t32_tunctl.c 's/if (!ch && !t32_fs_zoom_req_ok(buf))/if (0)/'
	m t32/tx_isp_t32_core.c 's/if (!ret && !t32_fs_zoom_time_ok())/if (0)/'
	m t41/tx_isp_t41_recovered.c 's/ || !t41_msca_zooms_ok(req, 0, NULL))/)/'
	m t41/tx_isp_t41_recovered.c 's/if (!t41_msca_zooms_ok(NULL, 0, NULL))/if (0)/'
	m t41/tx_isp_t41_recovered.c 's/} else if (!(desc\[0\] & 1U)) {/} else if (0) {/'
	m t41/tx_isp_t41_recovered.c 's/(unsigned long long)line \* 7)/(unsigned long long)line * 9)/'
	m t41/tx_isp_t41_recovered.c 's/if (!enlarge || !line || /if (!line || /'
	m t41/tx_isp_t41_recovered.c 's/(uint32_t)t41_msca_zoom_field(req, 4, ch) : par\[1\];/(uint32_t)t41_msca_zoom_field(req, 4, ch) : win_h;/'
	[ $k = $t_ ] || exit 1
	echo "$n: $k/$t_ mutants killed"
fi
echo "$n: ok"
