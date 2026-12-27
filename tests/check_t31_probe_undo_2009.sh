#!/bin/sh
# check_t31_probe_undo_2009.sh [--mutate] [driver/t31]   (Lu-Fi/openimp#2009, A14 / A16)
# Probe error paths of the T31 ISP platform devices (source rules):
#  - tx_isp_subdev_init takes back the subdev slot / VIN pointer it published before it returns an error;
#  - an IRQ is never requested with a dev_id on the stack; a failed request returns the stock's -4 (0xa2e4);
#  - tx_isp_core_probe never frees ourISPdev and leaves through tx_isp_core_probe_undo after its first step;
#  - the frame-source probe undoes tx_isp_subdev_init and frees each buffer once;
#  - tx_isp_init notices a failed core probe and tears down with tx_isp_exit (platform drivers, IRQs, device nodes).
# --mutate: mutants must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
n=check_t31_probe_undo_2009
if [ $mut = 1 ]; then
	k=0
	while IFS='|' read -r file expr; do
		[ -n "$file" ] || continue
		w=$(mktemp -d); cp "$d"/tx_isp_core.c "$d"/tx_isp_subdev.c "$d"/tx_isp_fs.c "$d"/tx_isp_module.c "$w/"
		sed -i "$expr" "$w/$file"
		cmp -s "$d/$file" "$w/$file" && { echo "$n: mutation did not apply: $file $expr"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $file $expr"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done <<'M'
tx_isp_subdev.c|s/^    tx_isp_subdev_unpublish(sd);$//
tx_isp_subdev.c|s/^\t\treturn -4;.*/\t\treturn -EBUSY;/
tx_isp_subdev.c|s/} else if (platform_get_irq(pdev, 0) >= 0) {/} else if (0) {/
tx_isp_subdev.c|s/^\t\tourISPdev->vin_dev = NULL;$//
tx_isp_core.c|0,/^        goto err_undo;$/s//        return result;/
tx_isp_core.c|s/^                    goto err_undo;$/                    return result;/
tx_isp_core.c|s/^        tx_isp_free_irq(&isp_dev->sd_irq_info);$//
tx_isp_core.c|s/^        destroy_workqueue(fs_workqueue);$//
tx_isp_fs.c|s/^    tx_isp_subdev_deinit(&fs_dev->subdev);$//
tx_isp_fs.c|s/^    tx_isp_subdev_unpublish(&fs_dev->subdev);$//
tx_isp_module.c|s/^        if (!platform_get_drvdata(&tx_isp_core_platform_device)) {$/        if (0) {/
tx_isp_module.c|/^err_cleanup_platforms:$/,/^}$/s/^    tx_isp_exit();$//
M
	echo "$n: $k mutants caught"; exit 0
fi
python3 - "$d" "$n" <<'P'
import re, sys
d, n = sys.argv[1:3]; bad = 0
def src(f): return re.sub(r'/\*.*?\*/', '', open(d + '/' + f).read(), flags=re.S)
def fn(t, sig):
    i = t.find('\n' + sig + '\n{')
    if i < 0:
        print('%s: %s not found' % (n, sig)); sys.exit(1)
    return t[i:t.index('\n}', i)]
def need(ok, msg):
    global bad
    if not ok: print('%s: FAIL %s' % (n, msg)); bad = 1
s = src('tx_isp_subdev.c')
i = fn(s, 'int tx_isp_subdev_init(struct platform_device *pdev, struct tx_isp_subdev *sd,\n                      struct tx_isp_subdev_ops *ops)')
need('tx_isp_subdev_unpublish(sd);' in i[i.index('cleanup_irq:'):], 'tx_isp_subdev_init error exit does not unpublish')
need('struct tx_isp_irq_info irq_tmp' not in i and 'platform_get_irq(pdev, 0) >= 0' in i, 'IRQ request without a lasting dev_id')
u = fn(s, 'void tx_isp_subdev_unpublish(struct tx_isp_subdev *sd)')
need('ourISPdev->subdevs[i] = NULL;' in u and 'ourISPdev->vin_dev = NULL;' in u, 'unpublish misses the slot or the VIN pointer')
r = fn(s, 'int tx_isp_request_irq(struct platform_device *pdev, struct tx_isp_irq_info *irq_info)')
need('return -4;' in r, 'tx_isp_request_irq failure is not -4')
c = src('tx_isp_core.c'); p = fn(c, 'int tx_isp_core_probe(struct platform_device *pdev)')
need(not re.search(r'kfree\((isp_dev|ourISPdev)\)', p), 'tx_isp_core_probe frees ourISPdev')
need('tx_isp_core_probe_undo(pdev, isp_dev);' in p[p.index('err_undo:'):], 'err_undo does not undo')
q = p[p.index('fs_workqueue = create_singlethread_workqueue'):p.index('err_undo:')]
need(re.findall(r'\breturn\b[^;]*;', q) == ['return 0;'], 'an error return after the workqueue does not go through err_undo')
x = fn(c, 'static void tx_isp_core_probe_undo(struct platform_device *pdev, struct tx_isp_dev *isp_dev)')
for w in ('isp_core_tuning_deinit(isp_dev);', 'tx_isp_free_irq(&isp_dev->sd_irq_info);', 'tx_isp_subdev_deinit(&isp_dev->sd);',
          'tx_isp_subdev_unpublish(&isp_dev->sd);', 'destroy_workqueue(fs_workqueue);', 'kfree(isp_dev->subdev_list);'):
    need(w in x, 'tx_isp_core_probe_undo lacks ' + w)
f = fn(src('tx_isp_fs.c'), 'int tx_isp_fs_probe(struct platform_device *pdev)')
e = f[f.index('\nerror_cleanup:'):]; e = e[:e.index('return ret;')]
for w in ('tx_isp_subdev_deinit(&fs_dev->subdev);', 'tx_isp_subdev_unpublish(&fs_dev->subdev);'):
    need(w in e and e.index(w) < e.index('kfree(fs_dev);'), 'tx_isp_fs_probe error exit lacks ' + w)
need(f.count('kfree(channels_buffer);') == 1, 'tx_isp_fs_probe frees channels_buffer twice')
m = fn(src('tx_isp_module.c'), 'static int tx_isp_init(void)')
a = m.index('ret = tx_isp_subdev_platform_init();')
need(re.search(r'if \(!platform_get_drvdata\(&tx_isp_core_platform_device\)\) \{\s*ret = -ENODEV;\s*goto err_cleanup_platforms;', m[a:]), 'tx_isp_init does not notice a failed core probe')
z = m[m.index('\nerr_cleanup_platforms:'):]; z = z[:z.index('return ret;')]
need('tx_isp_exit();' in z, 'the tx_isp_init error path leaves drivers / IRQs / nodes behind')
if not bad: print('%s: OK' % n)
sys.exit(bad)
P
