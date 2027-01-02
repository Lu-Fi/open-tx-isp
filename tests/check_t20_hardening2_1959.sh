#!/bin/sh
# openimp #1959: T10/T20 hardening batch 2 (A-05 S_CROP sums, A-07 pipeline rollback index and set_clk result,
# A-09 CSI clock / resource error paths, A-10 G_FMT priv, N-02 ext-memory / i2c write bounds).  Host test on the
# real source text plus a source guard for A-09; --mutate restores each stock form and must fail.  Beyond vendor
# (error paths only, docs/BEYOND_VENDOR.md).
set -e
d=$(cd "$(dirname "$0")" && pwd)
S=$d/../driver/t20
FW=$("$d/t20_fw/onefile.sh")
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
cut_all() { # frame-channel.c device.c firmware.c -> $w/*.c
	awk '/^	if\(a->c.top < 0\|\| a->c.left < 0/{f=1} f{print} f&&/\)\{$/{exit}' "$1" | sed '$s/{$//' > "$w/crop.c"
	awk '/^static int frame_channel_vidioc_g_fmt_vid_cap\(/{f=1} f{print} f&&/^}/{exit}' "$1" > "$w/gfmt.c"
	awk '/^static int tx_isp_media_pipeline_set_clk\(/{f=1} /^static int tx_isp_media_pipeline_prepare\(/{f=0}
	     /^static int tx_isp_media_pipeline_init\(/{f=1} /^(static )?struct tx_isp_media_pipeline_ops/{f=0} f' "$2" |
		awk '/^static int tx_isp_media_pipeline_reset\(/{f=1} f&&/^}/{f=0; next} !f' > "$w/pipe.c"
	# the 3.10 forms of the stream questions (tx_isp_t20_osdep_dev.h)
	awk '/^#else/{p=1} p&&/^#define osdep_stream_/' "$S/tx_isp_t20_osdep_dev.h" > "$w/osdep.h"; cat "$w/pipe.c" >> "$w/osdep.h"; mv "$w/osdep.h" "$w/pipe.c"
	awk '/^int32_t APICAL_WRITE_32\([^;]*$/{f=1} f{print} f&&/^}/{f=0}' "$3" > "$w/apw.c"
	awk '/^void i2c_io_write_sample\([^;]*$/{f=1} f{print} f&&/^}/{exit}' "$3" > "$w/i2cw.c"
	for x in crop gfmt pipe apw i2cw; do [ -s "$w/$x.c" ] || { echo "FAIL: $x not found"; return 1; }; done
}
run() {
	$CC -O1 -w -DCROP_FILE="\"$w/crop.c\"" -DGFMT_FILE="\"$w/gfmt.c\"" -DPIPE_FILE="\"$w/pipe.c\"" \
		-DAPW_FILE="\"$w/apw.c\"" -DI2CW_FILE="\"$w/i2cw.c\"" -o "$w/t" "$d/t20_hardening2_1959_host.c" && "$w/t"
}
csi_ok() { # A-09 source guard
	awk '/Failed to set %s clock rate/{getline; print; exit}' "$1" | grep -q 'clk_put(clks\[i\]);' &&
	awk '/res = platform_get_resource\(pdev, IORESOURCE_MEM, 0\);/{getline; print; exit}' "$1" | grep -q 'if (!res)'
}
cut_all "$S/tx_isp_t20_chan_node.c" "$S/tx_isp_t20_module_dev.c" "$FW"
run
csi_ok "$S/tx_isp_t20_input_csi.c" || { echo "FAIL: CSI clk_put / resource check missing"; exit 1; }
if [ "$1" = "--mutate" ]; then
	n=0
	mut() { # name, file key (fc|dev|fw|csi), perl -0 expression
		case $2 in fc) o=$S/tx_isp_t20_chan_node.c;; dev) o=$S/tx_isp_t20_module_dev.c;; fw) o=$FW;; csi) o=$S/tx_isp_t20_input_csi.c;; esac
		perl -0pe "$3" "$o" > "$w/m.src"
		cmp -s "$o" "$w/m.src" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if [ "$2" = csi ]; then
			if csi_ok "$w/m.src"; then echo "FAIL: mutant $1 passes"; exit 1; fi
		else
			a=$S/tx_isp_t20_chan_node.c; b=$S/tx_isp_t20_module_dev.c; c=$FW
			case $2 in fc) a=$w/m.src;; dev) b=$w/m.src;; fw) c=$w/m.src;; esac
			cut_all "$a" "$b" "$c"
			if run > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		fi
		n=$((n + 1))
	}
	mut crop_sum32 fc 's/\(s64\)a->c.left \+ a->c.width/a->c.left + a->c.width/'
	mut crop_top32 fc 's/\(s64\)a->c.top \+ a->c.height/a->c.top + a->c.height/'
	mut gfmt_priv fc 's/\n\tf->fmt.pix.priv = 0;[^\n]*//'
	mut init_index dev 's/(\t\t\/\* #1959 A-07: a walk[^\n]*\n)\t\tif \(index >= TX_ISP_MAX_GRP_IDX\)\n\t\t\tindex = TX_ISP_MAX_GRP_IDX - 1;\n/$1/'
	mut stream_index dev 's/\t\tif \(index >= TX_ISP_MAX_GRP_IDX\)\t\/\* #1959 A-07 \*\/\n\t\t\tindex = TX_ISP_MAX_GRP_IDX - 1;\n//'
	mut clk_ret dev 's/(\t\t\tsd = p->subdevs\[index\];\n\t\t\t)(v4l2_subdev_call\(sd, core, ioctl, VIDIOC_ISP_PRIVATE_IOCTL, &ioctl\);\n\t\t\})/$1ret = $2/'
	mut w32_bound fw 's/if \(offset > 0xf8u - 4u\)/if (offset >= 0xf8u)/'
	mut i2cw_size fw 's/(never more than buf\[\] holds \*\/\n)\tif \(sample_size > 4\)\n\t\treturn;\n/$1/'
	mut csi_clkput csi 's/\t\t\t\tclk_put\(clks\[i\]\);\t\/\* #1959 A-09[^\n]*\n//'
	mut csi_res csi 's/\tif \(!res\) \{\t\/\* #1959 A-09 \*\/\n\t\tv4l2_err\(v4l2_dev, "No memory resource\\n"\);\n\t\tret = -ENXIO;\n\t\tgoto mem_region_failed;\n\t\}\n//'
	echo "check_t20_hardening2_1959: $n mutants die"
fi
