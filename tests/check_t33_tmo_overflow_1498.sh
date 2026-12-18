#!/bin/sh
# check_t33_tmo_overflow_1498.sh [driver]   (Lu-Fi/openimp#1498)
# Source guard: the T33 ISR runs the vendor's tisp_tmo_s0s1_overflow_process (lib_tisp_intp_handler 0xf4e3c..0xf4e58)
# after it acknowledged a non-zero error status 0x30068 (our sta2), for stIspInitPar 904 <= 1 (vendor: < 3, one
# sensor built here); the block itself is proven by t33_binoracle/tmoQ.  With MUT=1 one-token mutations must fail.
d=${1:-$(dirname "$0")/../driver}
hw=$d/t32/tx_isp_t32_hw.c
[ -f "$hw" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
chk() {	# chk FILE: 0 = all wiring present
	f=$1; bad=0
	body() { awk -v F="$2" '$0 ~ "^static .*" F "\\(" && $0 !~ ";$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
	awk '/isp_wr\(T32_INT2_STA - 4, sta2\);/ {getline; getline; if ($0 ~ /if \(sta2\)/) {getline; if ($0 ~ /t33_tmo_overflow\(\);/) ok=1}} END {exit !ok}' "$f" || { echo "  ISR does not run the overflow process after the 0x30068 ack"; bad=1; }
	body "$f" t33_tmo_overflow | grep -q 't33_tmo_overflow_process(t33_g16_tmo_info, t33_bst_cfg_mode, &t33_st_isp_init_par_mode\[226\], &t33_tmoq_sp_ops);' || { echo "  overflow call"; bad=1; }
	body "$f" t33_tmo_overflow | grep -q 'if (!t33_tmo_live() || t33_st_isp_init_par_mode\[226\] > 1)' || { echo "  overflow gate"; bad=1; }
	grep -q '.ramv = t33_g16_tmo_vi0, .cfg_trig = t33_tmo_fd_trig' "$f" || { echo "  ramV / trigger ops"; bad=1; }
	return $bad
}
chk "$hw" || { echo "check_t33_tmo_overflow_1498: FAIL (TMO overflow error path of the vendor not wired)"; exit 1; }
if [ -n "$MUT" ]; then
	W=$(mktemp -d); trap 'rm -rf $W' EXIT; nm=0; nf=0
	while IFS='|' read -r a b; do
		[ -n "$a" ] || continue
		python3 -c 'import sys; a,b,p,o=sys.argv[1:5]; t=open(p).read(); sys.exit(1) if a not in t else open(o,"w").write(t.replace(a,b,1))' "$a" "$b" "$hw" $W/hw.c || { echo "check_t33_tmo_overflow_1498: mutation text not found: $a"; exit 1; }
		if chk $W/hw.c > /dev/null; then echo "check_t33_tmo_overflow_1498: mutation NOT detected: $a"; nf=$((nf + 1)); else nm=$((nm + 1)); fi
	done <<'M'
		t33_tmo_overflow();|		(void)0;
	if (sta2)		/* vendor: error status|	if (sta)		/* vendor: error status
[226] > 1)|[226] > 3)
t33_tmo_overflow_process(t33_g16_tmo_info, t33_bst_cfg_mode,|t33_tmo_overflow_process(t33_g16_tmo_info, 0,
.ramv = t33_g16_tmo_vi0,|.ramv = NULL,
.cfg_trig = t33_tmo_fd_trig }|.cfg_trig = NULL }
M
	echo "check_t33_tmo_overflow_1498: mutations $nm detected, $nf not detected"; [ $nf = 0 ] || exit 1
fi
echo "check_t33_tmo_overflow_1498: OK"
