#!/bin/sh
# check_ho1224_t31.sh [--mutate]   (Lu-Fi/openimp#1820, hand oracles 2026-12-24; #1913)
# T31 functions the automatic binary oracle cannot generate a spec for (UNGEN: the stock wrappers call through the
# kernel interface table, ours call the kernel function; two helpers are ours only):
#   tx_isp_core.c    private_capable private_clk_put private_i2c_transfer private_i2c_set_clientdata
#                    private_i2c_del_driver private_i2c_add_driver private_i2c_add_driver_addr
#   tx_isp_csi.c     tx_isp_csi_slake_subdev
#   tx_isp_tuning.c  tisp_sdns_refresh_gain (= stock tisp_sdns_all_reg_refresh(gain))
# The stock tx-isp-t31.ko function and our object (built here with the kernel recipe, tests/ho1224_kobj.sh) run in
# Unicorn on random and edge states: tools/ko_emu/oracle_ho1224_t31.py (what is compared and why: its header).
# --mutate: the unchanged tree must pass first; then every source mutation is BUILT and must make the oracle of its
# function report mismatches (a mutant that does not apply, does not build or stops the oracle is a failure).
# Inputs: T31_OEM_KO, the compile recipe (T31_KCC), python3 with unicorn + pyelftools; without them SKIP.
N=check_ho1224_t31
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); PY=$R/tools/ko_emu/oracle_ho1224_t31.py
KO=${T31_OEM_KO:-}
if [ ! -r "$KO" ] || [ ! -r "${HO_KCC:-${T31_KCC:-}}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T31_OEM_KO / T31_KCC / python3 unicorn+pyelftools missing)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
NOINL="-fno-inline -fkeep-static-functions"
unit_of() { case $1 in priv) echo tx_isp_core;; csi) echo tx_isp_csi;; sdns) echo tx_isp_tuning;; esac; }
build() {	# build <part> <tree> <out.o>
	u=$(unit_of "$1"); fl=; [ "$1" = sdns ] && fl=$NOINL
	bash "$H/ho1224_kobj.sh" t31 "$u" "$3" "$2" $fl || { echo "$N: build of $u failed"; tail -5 "$3.log"; return 1; }
}
echo "$N: vendor ko md5 $(md5sum "$KO" | cut -c1-8)"
for p in priv csi sdns; do
	build $p "$R" "$W/$p.o" || exit 1
	case $p in priv) n=${N_PRIV:-2000};; csi) n=${N_CSI:-6000};; sdns) n=${N_SDNS:-400};; esac
	python3 "$PY" $p "$KO" "$W/$p.o" --n $n > "$W/$p.log" 2>&1 || { tail -12 "$W/$p.log"; echo "$N: FAILED ($p differs from the vendor)"; exit 1; }
	grep -E '^oracle_ho1224_t31 |^stock table' "$W/$p.log"
done
[ "$(cat "$W"/priv.log "$W"/csi.log "$W"/sdns.log | grep -c ': 0 mismatches in [1-9]')" = 9 ] || { echo "$N: FAILED (not all 9 functions ran)"; exit 1; }
echo "$N: ok (9 functions equal to the vendor)"
[ $mut = 1 ] || exit 0
k=0; n=0; bad=0; j=0; J=${HO_JOBS:-4}
mtree() {	# a copy of the tree: driver/t31 real files, everything else links
	rm -rf "$M/m"; mkdir -p "$M/m/driver/t31"
	for e in "$R"/*; do [ "$(basename "$e")" = driver ] || ln -s "$e" "$M/m/"; done
	for e in "$R"/driver/*; do [ "$(basename "$e")" = t31 ] || ln -s "$e" "$M/m/driver/"; done
	cp -a "$R/driver/t31/." "$M/m/driver/t31/"
}
mutant1() {	# mutant <part> <function> <label> <sed script> [forwarder that must see it too]
	u=$(unit_of "$1"); mtree
	sed -i "$4" "$M/m/driver/t31/$u.c"
	if cmp -s "$M/m/driver/t31/$u.c" "$R/driver/t31/$u.c"; then echo "$N: mutation $3 did not change $u.c"; return; fi
	build "$1" "$M/m" "$M/m.o" > "$M/mb.log" 2>&1 || { echo "$N: mutation $3 does not build"; tail -3 "$M/mb.log"; return; }
	python3 "$PY" "$1" "$KO" "$M/m.o" --n 400 > "$M/m.log" 2>&1; rc=$?
	if [ $rc = 1 ] && grep -qE "^oracle_ho1224_t31 $2: [1-9][0-9]* mismatches in " "$M/m.log"; then
		echo "$N: mutation $3 killed ($(grep -E ': [1-9][0-9]* mismatches in ' "$M/m.log" | sed 's/^oracle_ho1224_t31 //' | tr '\n' ';'))"
		# forwarder rule (#1844): the callee's mutant must also die through the forwarder's own cases
		if [ -n "$5" ]; then
			if grep -qE "^oracle_ho1224_t31 $5: [1-9][0-9]* mismatches in " "$M/m.log"; then echo "FORWARDER-PROVEN $5 via $2 mutant $3"
			else echo "$N: mutation $3 of $2 is not seen through the forwarder $5"; fi
		fi
	else
		echo "$N: mutation $3 survived or broke the oracle (rc $rc)"; tail -3 "$M/m.log"
	fi
}
mutant() {	# one mutant as a background job, at most $J at a time (each has its own tree copy and object)
	n=$((n + 1)); M=$W/j$n; mkdir -p "$M"
	( mutant1 "$@" ) > "$W/r.$n" 2>&1 &
	j=$((j + 1)); [ $j -lt $J ] || { wait; j=0; }
}
mutant priv private_capable cap_negated '/^bool private_capable/,/^}/s/return capable(cap);/return !capable(cap);/'
mutant priv private_capable cap_arg '/^bool private_capable/,/^}/s/return capable(cap);/return capable(cap + 1);/'
mutant priv private_clk_put clk_put_null '/^void private_clk_put/,/^}/s/clk_put(clk);/clk_put(NULL);/'
mutant priv private_i2c_transfer xfer_num '/^int private_i2c_transfer/,/^}/s/i2c_transfer(adap, msgs, num);/i2c_transfer(adap, msgs, num + 1);/'
mutant priv private_i2c_transfer xfer_ret '/^int private_i2c_transfer/,/^}/s/return i2c_transfer(adap, msgs, num);/return -i2c_transfer(adap, msgs, num);/'
mutant priv private_i2c_set_clientdata clientdata_value '/^void private_i2c_set_clientdata/,/^}/s/i2c_set_clientdata(client, data);/i2c_set_clientdata(client, client);/'
mutant priv private_i2c_del_driver del_no_sinfo '/^void private_i2c_del_driver/,/^}/{/tx_isp_sinfo_driver_del(driver);/d}'
mutant priv private_i2c_del_driver del_null '/^void private_i2c_del_driver/,/^}/s/    i2c_del_driver(driver);/    i2c_del_driver(NULL);/'
mutant priv private_i2c_add_driver add_addr_one '/^int private_i2c_add_driver(struct/,/^}/s/private_i2c_add_driver_addr(driver, 0);/private_i2c_add_driver_addr(driver, 1);/'
mutant priv private_i2c_add_driver_addr add_error_dropped '/^int private_i2c_add_driver_addr/,/^}/s/^        return ret;$/        return 0;/' private_i2c_add_driver
mutant priv private_i2c_add_driver_addr add_addr_lost '/^int private_i2c_add_driver_addr/,/^}/s/tx_isp_sinfo_driver_add(driver, default_i2c_addr,/tx_isp_sinfo_driver_add(driver, 0,/'
mutant priv private_i2c_add_driver_addr add_sinfo_error_returned '/^int private_i2c_add_driver_addr/,/^}/s/^    return 0;$/    return sinfo_ret;/' private_i2c_add_driver
S='/^int tx_isp_csi_slake_subdev/,/^}/'
mutant csi tx_isp_csi_slake_subdev slake_stream_state "${S}s/    if (state == 4) {/    if (state == 3) {/"
mutant csi tx_isp_csi_slake_subdev slake_stream_arg "${S}s/        csi_video_s_stream(sd, 0);/        csi_video_s_stream(sd, 1);/"
mutant csi tx_isp_csi_slake_subdev slake_init_state "${S}s/    if (csi_raw_state_get(csi_dev) == 3) {/    if (csi_raw_state_get(csi_dev) == 4) {/"
mutant csi tx_isp_csi_slake_subdev slake_ready_state "${S}s/    if (csi_raw_state_get(csi_dev) == 2) {/    if (csi_raw_state_get(csi_dev) == 1) {/"
mutant csi tx_isp_csi_slake_subdev slake_new_state "${S}s/        csi_raw_state_set(csi_dev, 1);/        csi_raw_state_set(csi_dev, 0);/"
mutant csi tx_isp_csi_slake_subdev slake_clk_order "${S}s/            for (i = sd->clk_num - 1; i >= 0; i--) {/            for (i = 0; i < sd->clk_num; i++) {/"
mutant csi tx_isp_csi_slake_subdev slake_clks_err_ptr "${S}s/ \&\& (unsigned long)sd->clks < 0xfffff001//"
mutant csi tx_isp_csi_slake_subdev slake_no_unlock "${S}s/^    mutex_unlock(\&csi_dev->mlock);$/    ;/"
S='/^void tisp_sdns_refresh_gain/,/^}/'
mutant sdns tisp_sdns_refresh_gain sdns_gain "${S}s/    tisp_sdns_intp(gain);/    tisp_sdns_intp(gain + 1);/"
mutant sdns tisp_sdns_refresh_gain sdns_no_intp "${S}{/    tisp_sdns_intp(gain);/d}"
mutant sdns tisp_sdns_refresh_gain sdns_no_refresh "${S}{/    tisp_sdns_all_reg_refresh();/d}"
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; if grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i"; then k=$((k + 1)); else bad=1; fi; ! grep -q "is not seen through the forwarder" "$W/r.$i" || bad=1; done
[ $bad = 0 ] && [ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k source mutations killed"
