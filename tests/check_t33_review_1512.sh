#!/bin/sh
# check_t33_review_1512.sh [driver]   (Lu-Fi/openimp#1512 ..., T32 / T33 review 2026-12-18)
# Source guard for the T33 review fixes of 2026-12-18:
#  - #1512: t32_hw_stream_off (T33) ends the defog / LCE / AF works after the interrupt enables are 0, like the
#    AE / AWB detach (vendor lib_tisp_deinit 0x262b4: defog, af, lce deinit before tisp_top_deinit), so no work
#    of the last frame reads an ISP register after the last close gated the clock;
#  - #1513: the MSCA address-FIFO drain in the hard interrupt (t32_fs_done_irq) is bounded by T32_FS_POP_MAX
#    = T32_FS_MAX_BUFS + 1 pops in both the IVDC and the buffer branch (vendor ispcore_channel_framedone_process
#    reads one entry per done); a cut drain is counted;
#  - #1514: /dev/isp-m0 has the vendor tuning state (struct +144: 1 idle, 2 closed, 3 open): the first /dev/tx-isp
#    open sets closed (ispcore_activate_module event 0x4000000), the last close idle (ispcore_slake_module
#    0x4000001), isp_core_tunning_open (0x73a8) -1 unless closed (no second opener), the ioctl (0xae48) -1 unless
#    open, the release (0x7330) closed; frame channel REQBUFS and release run under f->op, the table under f->lock;
#  - #1516: DQBUF reads ts / seq inside f->lock; the misc devices are registered after t32_hw_init (vendor
#    tx_isp_probe registers /dev/tx-isp after the subdevice probes) and deregistered first; MEMORY_MALLOC answers
#    -ENOMEM above the page allocator's largest order (vendor failed kmalloc -> -12) instead of a WARN;
#    the AE-histogram interrupt kicks the T32 per-frame work only on T32 (T33L proc: 0 runs, vendor has none);
# Without an argument it also checks itself: every mutation of a copy of the sources must be reported.
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t32/tx_isp_t32_hw.c" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
fbody() { awk -v F="$2" '$0 ~ "^[a-z].*[ *]" F "\\(.*\\)$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
# line of the first match of $2 (fixed string) in stdin, 0 if none
first() { grep -nF -m1 "$1" | cut -d: -f1 | grep . || echo 0; }
run() {		# run <driver dir>: prints the findings, returns their number
	D=$1; n=0
	# #1512: works stopped in t32_hw_stream_off, after the last interrupt enable write
	B=$(fbody "$D/t32/tx_isp_t32_hw.c" t32_hw_stream_off)
	en=$(echo "$B" | first 'isp_wr(T32_INT4_EN, 0);')
	[ "$en" -gt 0 ] || { echo "check_t33_review_1512: t32_hw_stream_off without the INT4 enable write"; n=$((n + 1)); }
	for s in 't33_dpf_stop();' 't33_lcepf_stop();' 'cancel_work_sync(&t33_af_w);'; do
		l=$(echo "$B" | first "$s")
		{ [ "$l" -gt 0 ] && [ "$l" -gt "$en" ]; } ||
			{ echo "check_t33_review_1512: #1512 $s not in t32_hw_stream_off after the interrupt enables"; n=$((n + 1)); }
	done
	l=$(echo "$B" | first 't33_lcepf_stop();'); a=$(echo "$B" | first 'cancel_work_sync(&t33_af_w);')
	[ "$l" -gt 0 ] && [ "$a" -gt "$l" ] ||
		{ echo "check_t33_review_1512: #1512 AF work cancelled before the interrupt is synchronised"; n=$((n + 1)); }
	fbody "$D/t32/tx_isp_t32_hw.c" t33_lcepf_stop | grep -q 'synchronize_irq(isp_irq);' ||
		{ echo "check_t33_review_1512: #1512 t33_lcepf_stop without synchronize_irq"; n=$((n + 1)); }
	# #1513: bounded drain
	B=$(fbody "$D/t32/tx_isp_t32_fs.c" t32_fs_done_irq)
	echo "$B" | grep -q 'while (!t32_hw_msca_pop_done' &&
		{ echo "check_t33_review_1512: #1513 unbounded MSCA drain in t32_fs_done_irq"; n=$((n + 1)); }
	[ "$(echo "$B" | grep -cF 'for (n = 0; n < T32_FS_POP_MAX && !t32_hw_msca_pop_done(c, &y, &uv); n++)')" = 2 ] ||
		{ echo "check_t33_review_1512: #1513 drain not bounded in both branches"; n=$((n + 1)); }
	[ "$(echo "$B" | grep -cF 'if (n == T32_FS_POP_MAX)')" = 2 ] ||
		{ echo "check_t33_review_1512: #1513 cut drain not counted"; n=$((n + 1)); }
	grep -q '^#define T32_FS_POP_MAX	(T32_FS_MAX_BUFS + 1)$' "$D/t32/tx_isp_t32_fs.c" ||
		{ echo "check_t33_review_1512: #1513 T32_FS_POP_MAX not MAX_BUFS + 1"; n=$((n + 1)); }
	# #1514: tuning state machine
	C=$D/t32/tx_isp_t32_core.c
	grep -q '^static int t32_tun_state = T32_TUN_IDLE;$' "$C" && grep -q 'T32_TUN_IDLE = 1, T32_TUN_CLOSED = 2, T32_TUN_OPEN = 3' "$C" ||
		{ echo "check_t33_review_1512: #1514 tuning state not idle at load / values not the vendor's"; n=$((n + 1)); }
	B=$(fbody "$C" t32_isp_open)
	a=$(echo "$B" | first 't32_clks_activate();'); l=$(echo "$B" | first 't32_tun_state = T32_TUN_CLOSED;')
	[ "$a" -gt 0 ] && [ "$l" -gt "$a" ] && [ "$(echo "$B" | first 'mutex_unlock(&core.lock);')" -gt "$l" ] ||
		{ echo "check_t33_review_1512: #1514 first /dev/tx-isp open does not set the tuning state closed"; n=$((n + 1)); }
	B=$(fbody "$C" t32_isp_release)
	a=$(echo "$B" | first 't32_clks_deactivate();'); l=$(echo "$B" | first 't32_tun_state = T32_TUN_IDLE;')
	[ "$l" -gt 0 ] && [ "$a" -gt "$l" ] ||
		{ echo "check_t33_review_1512: #1514 last /dev/tx-isp close does not set the tuning state idle"; n=$((n + 1)); }
	B=$(fbody "$C" t32_m0_open)
	echo "$B" | grep -A1 -F 'if (t32_tun_state != T32_TUN_CLOSED)' | grep -q 'ret = -EPERM;' &&
		echo "$B" | grep -q 't32_tun_state = T32_TUN_OPEN;' ||
		{ echo "check_t33_review_1512: #1514 isp-m0 open not refused outside closed"; n=$((n + 1)); }
	fbody "$C" t32_m0_release | grep -q 't32_tun_state = T32_TUN_CLOSED;' ||
		{ echo "check_t33_review_1512: #1514 isp-m0 release does not close"; n=$((n + 1)); }
	B=$(fbody "$C" t32_m0_ioctl)
	l=$(echo "$B" | first 'if (ACCESS_ONCE(t32_tun_state) != T32_TUN_OPEN)'); a=$(echo "$B" | first 'if (cmd == T32_IOC_TUNING_DEFAULT)')
	[ "$l" -gt 0 ] && [ "$a" -gt "$l" ] && echo "$B" | grep -A1 -F 'if (ACCESS_ONCE(t32_tun_state) != T32_TUN_OPEN)' | grep -q 'return -EPERM;' ||
		{ echo "check_t33_review_1512: #1514 isp-m0 ioctl served while the tuning device is not open"; n=$((n + 1)); }
	# #1514: REQBUFS / release under f->op
	F=$D/t32/tx_isp_t32_fs.c
	B=$(awk '/case T32_IOC_FS_REQBUFS:/{p=1} p&&/case T32_IOC_FS_QBUF:/{exit} p' "$F")
	l=$(echo "$B" | first 'mutex_lock(&f->op);'); a=$(echo "$B" | first 'memset(f->buf, 0, sizeof(f->buf));')
	[ "$l" -gt 0 ] && [ "$a" -gt "$l" ] && echo "$B" | grep -q 't32_fs_streamoff_locked(f);' &&
		[ "$(echo "$B" | grep -c 'mutex_unlock(&f->op);')" = 2 ] && ! echo "$B" | grep -q 't32_fs_streamoff(f);' ||
		{ echo "check_t33_review_1512: #1514 REQBUFS not under f->op"; n=$((n + 1)); }
	echo "$B" | awk '/spin_lock_irqsave\(&f->lock, flags\);/{k=1} /memset\(f->buf/{if(k) ok=1} /spin_unlock_irqrestore/{k=0} END{exit !ok}' ||
		{ echo "check_t33_review_1512: #1514 REQBUFS table not under f->lock"; n=$((n + 1)); }
	B=$(fbody "$F" t32_fs_release)
	l=$(echo "$B" | first 'mutex_lock(&f->op);'); a=$(echo "$B" | first 'f->nbufs = 0;')
	[ "$l" -gt 0 ] && [ "$a" -gt "$l" ] && [ "$(echo "$B" | first 'mutex_unlock(&f->op);')" -gt "$a" ] && ! echo "$B" | grep -q 't32_fs_streamoff(f);' ||
		{ echo "check_t33_review_1512: #1514 frame channel release not under f->op"; n=$((n + 1)); }
	# #1516 item 4: DQBUF ts / seq inside the lock
	B=$(fbody "$F" t32_fs_dqbuf)
	u=$(echo "$B" | grep -n 'spin_unlock_irqrestore(&f->lock, flags);' | tail -1 | cut -d: -f1)
	for x in 'w[5] = b->ts.tv_sec;' 'w[6] = b->ts.tv_usec;' 'w[11] = b->seq;'; do
		l=$(echo "$B" | first "$x")
		{ [ "$l" -gt 0 ] && [ "$l" -lt "${u:-0}" ]; } || { echo "check_t33_review_1512: #1516 DQBUF reads $x after the unlock"; n=$((n + 1)); }
	done
	# #1516 item 6: devices after the hardware, removed first
	B=$(fbody "$C" tx_isp_t32_core_init)
	h=$(echo "$B" | first 'ret = t32_hw_init();'); sl=$(echo "$B" | first 'ret = t32_snapldc_init();')
	for x in 'ret = misc_register(&t32_isp_misc);' 'ret = misc_register(&t32_m0_misc);' 'ret = misc_register(&t32_ivdc_misc);' 'ret = t32_fs_register();'; do
		l=$(echo "$B" | first "$x")
		{ [ "$h" -gt 0 ] && [ "$l" -gt "$sl" ] && [ "$sl" -gt "$h" ]; } || { echo "check_t33_review_1512: #1516 $x not after the hardware init"; n=$((n + 1)); }
	done
	fbody "$F" t32_fs_init | grep -q 'misc_register' && { echo "check_t33_review_1512: #1516 t32_fs_init registers the frame channels"; n=$((n + 1)); }
	B=$(fbody "$C" tx_isp_t32_core_exit)
	l=$(echo "$B" | first 't32_fs_deregister();'); a=$(echo "$B" | first 't32_fs_stop_all();')
	[ "$l" -gt 0 ] && [ "$a" -gt "$l" ] && [ "$(echo "$B" | first 'misc_deregister(&t32_isp_misc);')" -lt "$a" ] ||
		{ echo "check_t33_review_1512: #1516 devices not removed first at exit"; n=$((n + 1)); }
	# #1516 item 7: no order beyond the allocator
	[ "$(grep -cE 'if \(get_order\((max_t\(u32, bi->size, T33_MEM_MIN_BYTES\)|bi->size)\) >= MAX_ORDER\)' "$C")" = 2 ] ||
		{ echo "check_t33_review_1512: #1516 MEMORY_MALLOC without the MAX_ORDER check (both variants)"; n=$((n + 1)); }
	# #1516 item 8: no T32 per-frame kick on T33
	B=$(fbody "$D/t32/tx_isp_t32_hw.c" t32_isp_irq)
	echo "$B" | awk '/^#ifndef TX_ISP_T33$/{k=1} /^#ifdef TX_ISP_T33$/{k=0} /^#endif/{k=0} /t32_pf_kick\(\);/{ if (k) ok++; else bad++ } END{exit !(ok == 1 && !bad)}' ||
		{ echo "check_t33_review_1512: #1516 t32_pf_kick in the T33 interrupt path"; n=$((n + 1)); }
	return $n
}
run "$d"; fail=$?
if [ -z "$1" ]; then
	T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; m=0; miss=0
	while IFS='|' read -r f e; do
		[ -n "$f" ] || continue
		m=$((m + 1)); rm -rf "$T/d"; mkdir -p "$T/d"
		cp -r "$d/t32" "$d/t33" "$T/d/"
		sed -i "$e" "$T/d/$f"
		cmp -s "$d/$f" "$T/d/$f" && { echo "check_t33_review_1512: mutation $m did not apply: $e"; miss=$((miss + 1)); continue; }
		run "$T/d" > /dev/null && { echo "check_t33_review_1512: mutation $m NOT detected: $e"; miss=$((miss + 1)); }
	done <<'MUT'
t32/tx_isp_t32_hw.c|/openimp #1512: the defog/,/^	cancel_work_sync(&t33_af_w);$/{/^	t33_dpf_stop();$/d}
t32/tx_isp_t32_hw.c|/openimp #1512: the defog/,/^	cancel_work_sync(&t33_af_w);$/{/^	t33_lcepf_stop();/d}
t32/tx_isp_t32_hw.c|/openimp #1512: the defog/,/^	cancel_work_sync(&t33_af_w);$/{/^	cancel_work_sync(&t33_af_w);$/d}
t32/tx_isp_t32_hw.c|/^	t32_vic_wr(0, T32_VIC_CTRL, 4);		\/\* stop + reset \*\/$/i\	cancel_work_sync(\&t33_af_w);
t32/tx_isp_t32_hw.c|/^static void t33_lcepf_stop(void)$/,/^}$/{/synchronize_irq(isp_irq);/d}
t32/tx_isp_t32_fs.c|0,/for (n = 0; n < T32_FS_POP_MAX \&\& !t32_hw_msca_pop_done(c, \&y, \&uv); n++)$/s//while (!t32_hw_msca_pop_done(c, \&y, \&uv))/
t32/tx_isp_t32_fs.c|s/for (n = 0; n < T32_FS_POP_MAX \&\& !t32_hw_msca_pop_done(c, \&y, \&uv); n++) {/while (!t32_hw_msca_pop_done(c, \&y, \&uv)) {/
t32/tx_isp_t32_fs.c|s/^#define T32_FS_POP_MAX	(T32_FS_MAX_BUFS + 1)$/#define T32_FS_POP_MAX	0x7fffffff/
t32/tx_isp_t32_fs.c|0,/^			if (n == T32_FS_POP_MAX)$/{/^			if (n == T32_FS_POP_MAX)$/,+1d}
t32/tx_isp_t32_core.c|s/^static int t32_tun_state = T32_TUN_IDLE;$/static int t32_tun_state = T32_TUN_CLOSED;/
t32/tx_isp_t32_core.c|/^		t32_tun_state = T32_TUN_CLOSED;	\/\* ispcore_activate_module/d
t32/tx_isp_t32_core.c|/^		t32_tun_state = T32_TUN_IDLE;	\/\* ispcore_slake_module/d
t32/tx_isp_t32_core.c|/^	if (t32_tun_state != T32_TUN_CLOSED)$/{n;s/ret = -EPERM;/ret = 0;/}
t32/tx_isp_t32_core.c|/^static int t32_m0_release/,/^}/{/t32_tun_state = T32_TUN_CLOSED;/d}
t32/tx_isp_t32_core.c|/^	if (ACCESS_ONCE(t32_tun_state) != T32_TUN_OPEN)$/,+1d
t32/tx_isp_t32_fs.c|/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/{/^		mutex_lock(&f->op);$/d}
t32/tx_isp_t32_fs.c|/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/{/^				mutex_unlock(&f->op);$/d}
t32/tx_isp_t32_fs.c|/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/s/t32_fs_streamoff_locked(f);/t32_fs_streamoff(f);/
t32/tx_isp_t32_fs.c|/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/{/^		v = rq\[0\] \&\& t32_ivdc_direct(f->ch);$/,/^		spin_unlock_irqrestore(&f->lock, flags);$/{/spin_lock_irqsave/d}}
t32/tx_isp_t32_fs.c|/^static int t32_fs_release/,/^}/{/mutex_lock(&f->op);/d}
t32/tx_isp_t32_fs.c|/^static int t32_fs_release/,/^}/s/t32_fs_streamoff_locked(f);/t32_fs_streamoff(f);/
t32/tx_isp_t32_fs.c|/^	\/\* #1516: inside the lock/,/^	w\[11\] = b->seq;$/{/^	w\[11\] = b->seq;$/d};/^	w\[3\] = T32_BUF_FLAG_TS_MONO | T32_BUF_FLAG_DONE;$/a\	w[11] = b->seq;
t32/tx_isp_t32_fs.c|/^	\/\* #1516: inside the lock/,/^	w\[11\] = b->seq;$/{/^	w\[5\] = b->ts.tv_sec;$/d};/^	w\[3\] = T32_BUF_FLAG_TS_MONO | T32_BUF_FLAG_DONE;$/a\	w[5] = b->ts.tv_sec;
t32/tx_isp_t32_core.c|/^	t32_clks_probe();$/a\	ret = misc_register(\&t32_isp_misc);
t32/tx_isp_t32_core.c|/^	ret = t32_fs_register();$/d;/^	ret = t32_fs_init();$/a\	ret = t32_fs_register();
t32/tx_isp_t32_fs.c|/^		f->misc.fops = &t32_fs_fops;$/a\		misc_register(\&f->misc);
t32/tx_isp_t32_core.c|/^	\/\* #1516: the devices first/,/^	misc_deregister(&t32_isp_misc);$/{/^	misc_deregister(&t32_isp_misc);$/d};/^	t32_fs_exit();$/a\	misc_deregister(\&t32_isp_misc);
t32/tx_isp_t32_core.c|/^	\/\* #1516: the devices first/,/^	misc_deregister(&t32_isp_misc);$/{/^	t32_fs_deregister();$/d}
t32/tx_isp_t32_core.c|/^	if (get_order(bi->size) >= MAX_ORDER)/,+1d
t32/tx_isp_t32_core.c|/^	if (get_order(max_t(u32, bi->size, T33_MEM_MIN_BYTES)) >= MAX_ORDER)$/,+1d
t32/tx_isp_t32_hw.c|/^		t32_bringup_ae_kick();$/a\		t32_pf_kick();
t32/tx_isp_t32_hw.c|/^		t32_pf_kick();$/d
MUT
	echo "check_t33_review_1512: $((m - miss))/$m mutations detected"
	[ $miss = 0 ] || fail=1
fi
[ $fail = 0 ] && echo "check_t33_review_1512: OK"
exit $fail
