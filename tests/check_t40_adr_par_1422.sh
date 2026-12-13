#!/bin/sh
# check_t40_adr_par_1422.sh [tx_isp_t40_recovered.c]   (openimp #1422)
#
# The T40 driver runs the C ADR (tx_isp_t40_adr.h): the OEM main_adr_paras block is never allocated, the
# parameters live in t40_adr->par.  The /dev/tisp ADR get (id 6, debug build) must read that block (OEM
# tisp_adr_param_array_get 0x5c68c: 5108 bytes + size) and the NULL-block test must look at t40_adr, not at
# main_adr_paras (old code: always "absent", the get returned length 0; an unguarded get read address 0).
# The set (id 6, enabled since the oracle proof tests/t40_adr_set_1422_oracle.sh) must go to t40_adr_param_set with
# the OEM steps (memcpy, both update flags, hard parameters, control registers) and write neither main_adr_paras nor
# isp_memopt (the lift's flag target).
# Exit 0 = ok, 1 = wrong, 2 = usage.
f=${1:-$(dirname "$0")/../driver/t40/tx_isp_t40_recovered.c}
[ -f "$f" ] || { echo "usage: $0 [tx_isp_t40_recovered.c]" >&2; exit 2; }
# function body without /* */ comments
body() { awk -v n="$1" '$0 ~ "^[a-z].*[ *]" n "\\(" && $0 !~ /;[ \t]*$/ {p=1} p {print} p && /^}/ {exit}' "$f" |
	perl -0pe 's#/\*.*?\*/##gs'; }
rc=0
get=$(body tisp_adr_param_array_get)
absent=$(body t40_tisp_par_absent)
block=$(body t40_tisp_par_block)
[ -n "$get" ] && [ -n "$absent" ] && [ -n "$block" ] || { echo "check_t40_adr_par_1422: functions not found in $f"; exit 1; }
echo "$get" | grep -q 't40_adr->par' || { echo "check_t40_adr_par_1422: tisp_adr_param_array_get does not copy t40_adr->par"; rc=1; }
echo "$get" | grep -q 'T40_ADR_PAR_BYTES' || { echo "check_t40_adr_par_1422: tisp_adr_param_array_get: size is not T40_ADR_PAR_BYTES (5108)"; rc=1; }
echo "$get" | grep -q 'mutex_lock(&t40_adr_lock)' || { echo "check_t40_adr_par_1422: tisp_adr_param_array_get copies without t40_adr_lock"; rc=1; }
echo "$get$block" | grep -q 'main_adr_paras' && { echo "check_t40_adr_par_1422: main_adr_paras (never allocated) still used by the ADR get / block table"; rc=1; }
echo "$absent" | grep -q 'id == 0x06 && !sensor' && echo "$absent" | grep -q 't40_adr' ||
	{ echo "check_t40_adr_par_1422: t40_tisp_par_absent does not test t40_adr for the main ADR block"; rc=1; }
set=$(body tisp_adr_param_array_set)
setpar=$(body t40_tisp_set_par)
echo "$set" | grep -q 't40_adr_param_set(' || { echo "check_t40_adr_par_1422: tisp_adr_param_array_set does not use the C ADR store"; rc=1; }
echo "$set" | grep -q 'main_adr_paras\|isp_memopt' && { echo "check_t40_adr_par_1422: tisp_adr_param_array_set still writes main_adr_paras / isp_memopt"; rc=1; }
echo "$setpar" | grep -q 'p\[0\] != 0x06' || { echo "check_t40_adr_par_1422: /dev/tisp set id 6 (ADR) not enabled"; rc=1; }
h=$(dirname "$f")/tx_isp_t40_adr.h
for w in 't40_adr_hardpars_ctl(c);' 't40_adr_write_ctl(c);' 't40_adr_ev_changed = 1;' 't40_adr_tgain_changed = 1;' 'mutex_lock(&t40_adr_lock);'; do
	awk '/^static int t40_adr_param_set\(/ {p=1} p {print} p && /^}/ {exit}' "$h" | grep -qF "$w" ||
		{ echo "check_t40_adr_par_1422: t40_adr_param_set misses '$w' (OEM tisp_adr_param_array_set 0x5c778)"; rc=1; }
done
grep -q '^#define T40_ADR_PAR_BYTES[[:space:]]*5108U' "$(dirname "$f")/tx_isp_t40_adr.h" ||
	{ echo "check_t40_adr_par_1422: T40_ADR_PAR_BYTES is not the OEM 5108"; rc=1; }
[ $rc = 0 ] && echo "check_t40_adr_par_1422: ok"
exit $rc
