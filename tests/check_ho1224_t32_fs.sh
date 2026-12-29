#!/bin/sh
# check_ho1224_t32_fs.sh [driver] [--mutate]   (Lu-Fi/openimp#1820, hand oracle 2026-12-24)
# T32 / T33 frame channel glue of driver/t32/tx_isp_t32_fs.c: t32_fs_done_irq, t32_fs_dqbuf, t32_fs_ioctl,
# t32_fs_release, t32_fs_init, t32_fs_register, t32_fs_deregister, t32_fs_exit.  Our own functions (no vendor
# function of these names: tools/ko_emu/t3x_alias.tsv NOVENDOR), so the reference is the model in
# ho1224_t32_fs_host.c: the eight bodies are cut out of the driver source, built for the host with recording kernel
# shims and run on random and edge states (bounded MSCA drain #1513, REQBUFS / release under f->op and f->lock
# #1514, DQBUF stamp inside the lock and devices registered apart from the channel state #1516, user copy faults).
# --mutate: the unchanged source must pass first, then every source mutation must fail the run.
here=$(cd "$(dirname "$0")" && pwd)
mutate=0
[ "$1" = --mutate ] && { mutate=1; shift; }
d=${1:-$here/../driver}
[ "$2" = --mutate ] && mutate=1
CC=${CC:-cc}
N=check_ho1224_t32_fs
F=t32/tx_isp_t32_fs.c
[ -f "$d/$F" ] || { echo "usage: $0 [driver] [--mutate]" >&2; exit 2; }
fbody() { awk -v F="$2" '$0 ~ "^[a-z].*[ *]" F "\\(.*\\)$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
run() {		# run <driver dir> <rounds>: 0 = the model agrees
	D=$1; t=$(mktemp -d) || return 2
	grep -hE '^#define (T32_IOC_FS_[A-Z_]+|T32_MSCA_CHANNELS|T32_IVDC_Y_ADDR\(sensor\)|T32_IVDC_UV_ADDR\(sensor\)|T32_QBUF_Y_PA_WORD|T32_FCH_BYTES|T32_FCH_REMOTE|T32_FCH_INDEX|T32_DQ_FTYPE_[A-Z]+)[[:space:]]' \
		"$D/t32/tx_isp_t32_abi.h" "$D/t32/tx_isp_t32_msca.h" "$D/t32/tx_isp_t32_fch.h" "$D/t32/tx_isp_t32_fch_dq.h" "$D/t32/tx_isp_t32_fs_pm.h" > "$t/defs.h"
	{ sed -n '/^#define T32_FS_MAX_BUFS/,/^static struct t32_fchan fchan\[/p' "$D/$F"; grep -E '^#define T32_FS_POP_MAX[[:space:]]' "$D/$F"; } > "$t/types.h"
	for f in t32_fs_done_irq t32_fs_dqbuf t32_fs_ioctl t32_fs_release t32_fs_init t32_fs_register t32_fs_deregister t32_fs_exit; do
		fbody "$D/$F" $f > "$t/f.c"
		[ -s "$t/f.c" ] || { echo "$N: $f not found in $F"; rm -rf "$t"; return 1; }
		cat "$t/f.c"
	done > "$t/funcs.h"
	rc=1
	if $CC -O1 -Wall -Wextra -Wno-unused -Wno-unused-parameter -Wno-sign-compare -DHO_DEFS="\"$t/defs.h\"" -DHO_TYPES="\"$t/types.h\"" \
		-DHO_FUNCS="\"$t/funcs.h\"" "$here/ho1224_t32_fs_host.c" -o "$t/h" 2> "$t/cc.log"; then
		timeout 300 "$t/h" "$2" > "$t/out" 2>&1; rc=$?
		[ $rc -eq 0 ] || head -5 "$t/out"
	else
		echo "$N: host build failed"; head -5 "$t/cc.log"; rc=3
	fi
	rm -rf "$t"
	return $rc
}
run "$d" 20000 || { echo "$N: FAILED"; exit 1; }
echo "$N: ok (8 functions against the model, 20000 states each)"
[ $mutate = 1 ] || exit 0
k=0; n=0
mut() {		# mut <name> <sed script>: the mutated copy must differ from the source and fail the run
	n=$((n + 1)); m=$(mktemp -d); mkdir -p "$m/t32"
	for h in tx_isp_t32_abi.h tx_isp_t32_msca.h tx_isp_t32_fch.h tx_isp_t32_fch_dq.h tx_isp_t32_fs_pm.h tx_isp_t32_fs.c; do cp "$d/t32/$h" "$m/t32/"; done
	sed -i "$2" "$m/$F"
	if cmp -s "$m/$F" "$d/$F"; then echo "$N: mutation $1 did not change the source"
	else
		run "$m" 3000 >/dev/null 2>&1
		case $? in 0) echo "$N: mutation $1 survived";; 3) echo "$N: mutation $1 does not build (no proof)";; *) k=$((k + 1));; esac
	fi
	rm -rf "$m"
}
mut drain_unbounded '/^void t32_fs_done_irq/,/^}/s/for (n = 0; n < T32_FS_POP_MAX \&\& !t32_hw_msca_pop_done(c, \&y, \&uv); n++) {/for (n = 0; !t32_hw_msca_pop_done(c, \&y, \&uv); n++) {/'
mut drain_unbounded_ivdc '/^void t32_fs_done_irq/,/^}/s/for (n = 0; n < T32_FS_POP_MAX \&\& !t32_hw_msca_pop_done(c, \&y, \&uv); n++)$/for (n = 0; !t32_hw_msca_pop_done(c, \&y, \&uv); n++)/'
mut pop_max 's/^#define T32_FS_POP_MAX\t(T32_FS_MAX_BUFS + 1)$/#define T32_FS_POP_MAX\t(T32_FS_MAX_BUFS + 2)/'
mut cut_count_ivdc 's/^\t\t\t\tf->unmatched++;\t\t\/\* FIFO state never empty.*$/\t\t\t\t;/'
mut cut_count '/^\t\tif (n == T32_FS_POP_MAX)$/{n;s/f->unmatched++;/;/}'
mut match_state '/^void t32_fs_done_irq/,/^}/s/f->buf\[i\].state == BUF_HW \&\&/f->buf[i].state != BUF_IDLE \&\&/'
mut match_word '/^void t32_fs_done_irq/,/^}/s/f->buf\[i\].w\[T32_QBUF_Y_PA_WORD\] == y)/f->buf[i].w[T32_QBUF_Y_PA_WORD + 3] == y)/'
mut seq_pre 's/f->buf\[i\].seq = f->seq++;/f->buf[i].seq = ++f->seq;/'
mut done_slot 's/f->done\[(f->done_rd + f->done_n++) % T32_FS_MAX_BUFS\] = i;/f->done[f->done_n++ % T32_FS_MAX_BUFS] = i;/'
mut unmatched_count '/^\t\t\tif (i == f->nbufs) {$/{n;s/f->unmatched++;/;/}'
mut ivdc_push_always '/^void t32_fs_done_irq/,/^}/s/^\t\t\tif (f->streaming)$/\t\t\tif (1)/'
mut ivdc_frames '/^void t32_fs_done_irq/,/^}/s/^\t\tif (f->direct) {$/\t\tif (0) {/'
mut wake_in_lock '/^void t32_fs_done_irq/,/^}/{/^\t\tspin_unlock(&f->lock);$/d;s/^\t\t\twake_up_interruptible(&f->wq);$/\t\t\twake_up_interruptible(\&f->wq);\n\t\tspin_unlock(\&f->lock);/}'
mut dq_stamp_outside '/^static int t32_fs_dqbuf/,/^}/{/^\tw\[5\] = b->ts.tv_sec;$/d;s/^\tw\[0\] = i;$/\tw[0] = i;\n\tw[5] = b->ts.tv_sec;/}'
mut dq_seq_outside '/^static int t32_fs_dqbuf/,/^}/{/^\tw\[11\] = b->seq;$/d;s/^\tw\[0\] = i;$/\tw[0] = i;\n\tw[11] = b->seq;/}'
mut dq_requeue 's/b->state = f->direct \&\& f->streaming ? BUF_HW : BUF_IDLE;/b->state = f->direct ? BUF_HW : BUF_IDLE;/'
mut dq_flags '/^static int t32_fs_dqbuf/,/^}/s/T32_BUF_FLAG_TS_MONO | T32_BUF_FLAG_DONE/T32_BUF_FLAG_TS_MONO | T32_BUF_FLAG_QUEUED/'
mut dq_state_word '/^static int t32_fs_dqbuf/,/^}/s/^	w\[20\] = .*;/	w[20] = 1;/'
mut dq_wrap '/^static int t32_fs_dqbuf/,/^}/s/f->done_rd = (f->done_rd + 1) % T32_FS_MAX_BUFS;/f->done_rd = f->done_rd + 1;/'
mut dq_empty '/^static int t32_fs_dqbuf/,/^}/s/return -EAGAIN;/return 0;/'
mut dq_fps '/^static int t32_fs_dqbuf/,/^}/s/w\[15\] = t32_core_sensor_fps();/w[14] = t32_core_sensor_fps();/'
mut req_unlocked_off '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/s/t32_fs_streamoff_locked(f);/t32_fs_streamoff(f);/'
mut req_no_mutex '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/{/^\t\tmutex_lock(&f->op);$/d;/mutex_unlock(&f->op);/d}'
mut req_no_spin '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/{/^\t\tspin_lock_irqsave(&f->lock, flags);$/d;/^\t\tspin_unlock_irqrestore(&f->lock, flags);$/d}'
mut req_err_unlock '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/{/^\t\t\t\tmutex_unlock(&f->op);$/d}'
mut req_err_spin '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/{/^\t\t\t\tspin_lock_irqsave(&f->lock, flags);$/d;/^\t\t\t\tspin_unlock_irqrestore(&f->lock, flags);$/d}'
mut req_err_keep '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/{/^\t\t\t\tf->nbufs = 0;$/d}'
mut req_clamp '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/s/if (rq\[0\] > T32_FS_MAX_BUFS)/if (rq[0] > T32_FS_MAX_BUFS + 1)/'
mut req_direct_zero '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/s/v = rq\[0\] \&\& t32_ivdc_direct(f->ch);/v = t32_ivdc_direct(f->ch);/'
mut req_order '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/{/^\t\tt32_fs_streamoff_locked(f);$/d;s/^\t\tf->direct = v;$/\t\tf->direct = v;\n\t\tspin_unlock_irqrestore(\&f->lock, flags);\n\t\tt32_fs_streamoff_locked(f);\n\t\tspin_lock_irqsave(\&f->lock, flags);/}'
mut req_fault '/case T32_IOC_FS_REQBUFS:/,/case T32_IOC_FS_QBUF:/s/return copy_to_user(up, rq, sizeof(rq)) ? -EFAULT : 0;/copy_to_user(up, rq, sizeof(rq)); return 0;/'
mut qbuf_copy_on_error '/case T32_IOC_FS_QBUF:/,/case T32_IOC_FS_DQBUF:/s/if (!ret \&\& copy_to_user(up, w, sizeof(w)))/if (copy_to_user(up, w, sizeof(w)))/'
mut dqbuf_copy_on_error '/case T32_IOC_FS_DQBUF:/,/case T32_IOC_FS_STREAMON:/s/if (!ret \&\& copy_to_user(up, w, sizeof(w)))/if (copy_to_user(up, w, sizeof(w)))/'
mut streamon_ret '/case T32_IOC_FS_STREAMON:/,/case T32_IOC_FS_STREAMOFF:/s/return t32_fs_streamon(f);/t32_fs_streamon(f); return 0;/'
mut listen_copy '/case T32_IOC_FS_LISTEN_BUF:/,/case T32_IOC_FS_SET_BANKS:/s/if (!ret \&\& copy_to_user(up, \&v, sizeof(v)))/if (copy_to_user(up, \&v, sizeof(v)))/'
mut banks_fault 's/return copy_from_user(&v, up, sizeof(v)) ? -EFAULT : 0;/return 0;/'
mut unknown_ret '/^static long t32_fs_ioctl/,/^}/s/return -ENOTTY;/return 0;/'
mut fmt_block '/^static long t32_fs_ioctl/,/^}/s/return t32_frame_channel_vidioc_get_fmt(&t32_fs_fch_os, f->vch, (u32)arg);/return t32_frame_channel_vidioc_get_fmt(\&t32_fs_fch_os, fchan[0].vch, (u32)arg);/'
mut rel_keep_bufs '/^static int t32_fs_release/,/^}/{/^\tf->nbufs = 0;$/d}'
mut rel_keep_direct '/^static int t32_fs_release/,/^}/{/^\tf->direct = 0;$/d}'
mut rel_no_off '/^static int t32_fs_release/,/^}/{/^\tt32_fs_streamoff_locked(f);$/d}'
mut rel_no_mutex '/^static int t32_fs_release/,/^}/{/mutex_lock(&f->op);/d;/mutex_unlock(&f->op);/d}'
mut rel_no_spin '/^static int t32_fs_release/,/^}/{/spin_lock_irqsave(&f->lock, flags);/d;/spin_unlock_irqrestore(&f->lock, flags);/d}'
mut init_registers '/^int t32_fs_init/,/^}/s/^\t\tf->misc.fops = &t32_fs_fops;$/\t\tf->misc.fops = \&t32_fs_fops;\n\t\tmisc_register(\&f->misc);/'
mut init_index '/^int t32_fs_init/,/^}/s/t32_g_wr32(f->vch, T32_FCH_INDEX, c);/t32_g_wr32(f->vch, T32_FCH_INDEX, 0);/'
mut init_name '/^int t32_fs_init/,/^}/s/f->misc.name = f->name;/f->misc.name = fchan[0].name;/'
mut init_minor '/^int t32_fs_init/,/^}/s/f->misc.minor = MISC_DYNAMIC_MINOR;/f->misc.minor = 0;/'
mut reg_unwind '/^int t32_fs_register/,/^}/s/while (--c >= 0)/while (c-- >= 0)/'
mut reg_ret '/^int t32_fs_register/,/^}/s/^\t\t\treturn ret;$/\t\t\treturn 0;/'
mut reg_no_unwind '/^int t32_fs_register/,/^}/{/misc_deregister(&fchan\[c\].misc);/d;s/while (--c >= 0)/;/}'
mut dereg_stops '/^void t32_fs_deregister/,/^}/s/^\tint c;$/\tint c;\n\n\tt32_fs_stop_all();/'
mut dereg_none '/^void t32_fs_deregister/,/^}/s/misc_deregister(&fchan\[c\].misc);/;/'
mut exit_nothing '/^void t32_fs_exit/,/^}/s/t32_fs_stop_all();/;/'
mut exit_deregisters '/^void t32_fs_exit/,/^}/s/t32_fs_stop_all();/t32_fs_stop_all(); misc_deregister(\&fchan[0].misc);/'
echo "$N: $k/$n source mutations killed"
[ $k -eq $n ] && [ $n -gt 0 ]
