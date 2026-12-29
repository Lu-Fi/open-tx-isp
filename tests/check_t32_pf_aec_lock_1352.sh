#!/bin/sh
# check_t32_pf_aec_lock_1352.sh [--mutate] [driver/t32]   (Lu-Fi/openimp#1352)
# Lock order aec_lock -> pf_lock (aec_ev_work runs the AE events under aec_lock; tisp_gamma_ev_update ->
# t32_pf_gamma_ev and the block refreshes take pf_lock).  Guard:
# 1) the stop / reset / exit / attach / session start paths of tx_isp_t32_tisp.c call t32_aec_detach() before they take pf_lock
#    (it cancels the AE event work); t32_aec_detach returns at once when not attached (the second call from
#    ae_free under pf_lock is a no-op);
# 2) t32_aec_tgain (called by pf_work_fn under pf_lock) takes no lock;
# 3) no function of tx_isp_t32_ae.c that takes aec_lock is called between mutex_lock(&pf_lock) and its unlock
#    in tx_isp_t32_tisp.c, except t32_aec_attach and t32_aec_start_expo (openimp #2591; the AE is detached there, see 1) and the detach no-op in ae_free.
# --mutate: each listed source mutation must fail the guard.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t32}
[ -f "$d/tx_isp_t32_tisp.c" ] && [ -f "$d/tx_isp_t32_ae.c" ] || { echo "usage: $0 [--mutate] [driver/t32]" >&2; exit 2; }
fn() { awk -v h="$2" 'index($0, h) == 1 {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() {
	t=$1/tx_isp_t32_tisp.c; a=$1/tx_isp_t32_ae.c
	for f in 'void t32_pf_reset(void)' 'void t32_pf_stop(void)' 'void t32_pf_exit(void)' 'int t32_pf_attach_ae(' 'void t32_ae_session_expo('; do
		b=$(fn "$t" "$f")
		[ -n "$b" ] || { echo "check_t32_pf_aec_lock_1352: $f not found"; return 1; }
		echo "$b" | awk '/t32_aec_detach\(\);/{d=1} /mutex_lock\(&pf_lock\)/{if(!d) bad=1; exit} END{exit bad || !d}' \
			|| { echo "check_t32_pf_aec_lock_1352: $f takes pf_lock before t32_aec_detach"; return 1; }
	done
	fn "$a" 'void t32_aec_detach(void)' | awk '/READ_ONCE\(aec_attached\)/{getline; if ($0 ~ /return;/) ok=1} END{exit !ok}' \
		|| { echo "check_t32_pf_aec_lock_1352: t32_aec_detach is not a no-op when detached"; return 1; }
	grep -q '	aec_attached = false;' "$a" && grep -q '	aec_attached = true;' "$a" \
		|| { echo "check_t32_pf_aec_lock_1352: aec_attached not maintained"; return 1; }
	fn "$a" 'bool t32_aec_tgain(u32 *g)' | grep -q 'mutex_lock' && { echo "check_t32_pf_aec_lock_1352: t32_aec_tgain takes a lock"; return 1; }
	# functions of tx_isp_t32_ae.c that take aec_lock
	locked=$(awk '/^[a-z].*\(.*\)$/{n=$0; sub(/\(.*/, "", n); sub(/.* \**/, "", n)} /mutex_lock\(&aec_lock\)/{print n}' "$a" | sort -u)
	awk -v L="$locked" 'BEGIN{n=split(L, x, "\n"); for(i=1;i<=n;i++) if (x[i] != "" && x[i] != "t32_aec_attach" && x[i] != "t32_aec_start_expo" && x[i] != "t32_aec_detach") k[x[i]]=1}
		/mutex_lock\(&pf_lock\)/{h=1} /mutex_unlock\(&pf_lock\)/{h=0}
		h{for (f in k) if (index($0, f "(")) {print "check_t32_pf_aec_lock_1352: " f " called under pf_lock (line " NR ")"; bad=1}}
		END{exit bad}' "$t" || return 1
	return 0
}
run "$d" || exit 1
echo "check_t32_pf_aec_lock_1352: ok (detach before pf_lock in 5 paths, idempotent detach, lock-free tgain, no aec_lock under pf_lock)"
[ $mut = 1 ] || exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
n=0
for m in 'tx_isp_t32_tisp.c@	t32_aec_detach();	/* outside pf_lock (#1352) */\n	mutex_lock(&pf_lock);\n	pf_free_locked();\n	mutex_unlock@	mutex_lock(&pf_lock);\n	pf_free_locked();\n	mutex_unlock' \
	 'tx_isp_t32_ae.c@	if (!READ_ONCE(aec_attached))\n		return;\n@' \
	 'tx_isp_t32_ae.c@	bool v = READ_ONCE(aec_ready) && READ_ONCE(aec_tgain_valid);\n@	bool v;\n\n	mutex_lock(&aec_lock);\n	v = aec_ready && aec_tgain_valid;\n	mutex_unlock(&aec_lock);\n' \
	 'tx_isp_t32_tisp.c@			g = READ_ONCE(tisp_tgain);@			g = READ_ONCE(tisp_tgain);\n		t32_aec_api_get(NULL);' \
	 'tx_isp_t32_tisp.c@	t32_aec_detach();	/* outside pf_lock (#1352): the AE events take aec_lock, then pf_lock */\n@'; do
	cp "$d"/tx_isp_t32_tisp.c "$d"/tx_isp_t32_ae.c "$T/"
	f=${m%%@*}; r=${m#*@}; from=${r%%@*}; to=${r#*@}
	python3 -c 'import sys; p, a, b = sys.argv[1:4]; a = a.encode().decode("unicode_escape"); b = b.encode().decode("unicode_escape"); s = open(p).read(); assert a in s, a; open(p, "w").write(s.replace(a, b, 1))' "$T/$f" "$from" "$to" \
		|| { echo "check_t32_pf_aec_lock_1352: mutation did not apply: $from"; exit 1; }
	run "$T" >/dev/null && { echo "check_t32_pf_aec_lock_1352: mutation survived: $from"; exit 1; }
	n=$((n + 1))
done
echo "check_t32_pf_aec_lock_1352: --mutate ok ($n/5)"
