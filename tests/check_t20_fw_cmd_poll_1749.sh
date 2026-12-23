#!/bin/sh
# openimp #1749: stock tx-isp-t20.ko isp_fw_process 0xe680 (t10 0xe250) calls apical_process (jalr s1 0xe6d4,
# t10 0xe2a4) and then apical_cmd_process (jalr s2 0xe6dc, t10 0xe2ac) in every loop, so the API mailbox
# (0x2048/0x204c) is polled like in the vendor driver.  Ours had the call after the simple-AWB step and under
# #if ISP_HAS_CONNECTION_DEBUG && ISP_HAS_API, macros that only the 3.10 SDK config header defines
# (external/ingenic-sdk .../apical_firmware_config.h), so a build without that header drops the poll silently.
# The guard checks the shared T10/T20 source: inside the loop of isp_fw_process, apical_cmd_process() follows
# apical_process() directly, with no preprocessor conditional in between or around it.  Optional:
# TX_ISP_T20_KO=<built .ko> also checks that the firmware loop of the module references apical_cmd_process.
set -e
SRC=${1:-"$(dirname "$0")/../driver/t20/sdk/source/apical-isp/tx-isp-core.c"}
[ -f "$SRC" ] || { echo "FAIL: $SRC missing"; exit 1; }
body=$(awk '/^static int isp_fw_process\(void \*data\)/{f=1} f{print} f&&/^}/{exit}' "$SRC" |
	sed -e 's://.*$::' | awk 'BEGIN{c=0} { line=$0; out="";
		while (length(line)) { if (c) { i=index(line,"*/"); if (!i) { line="" } else { line=substr(line,i+2); c=0 } }
			else { i=index(line,"/*"); if (!i) { out=out line; line="" } else { out=out substr(line,1,i-1); line=substr(line,i+2); c=1 } } }
		print out }')
[ -n "$body" ] || { echo "FAIL: isp_fw_process not found in $SRC"; exit 1; }
seq=$(printf '%s\n' "$body" | awk '
	/kthread_should_stop\(\)\) *\{/ && !loop { loop=1; next }
	loop && /^[ \t]*#[ \t]*(if|ifdef|ifndef|else|elif|endif)/ { print "I"; next }
	loop && /(^|[^_a-z])apical_process\(\)/ { print "P"; next }
	loop && /(^|[^_a-z])apical_cmd_process\(\)/ { print "C"; next }
	loop && /tx_isp_t20_simple_awb_thread\(\)/ { print "A"; next }
	loop && /tx_isp_t20_fw_parked\(\)/ { print "K"; exit }' | tr -d '\n')
case "$seq" in
*I*) ok=0 ;;
PC*K) ok=1 ;;
*) ok=0 ;;
esac
[ $ok = 1 ] || { echo "FAIL: isp_fw_process loop order is '$seq', want apical_process -> apical_cmd_process directly and unconditionally, before the park check (stock 0xe6d4/0xe6dc, #1749)"; exit 1; }
if [ -n "$TX_ISP_T20_KO" ]; then
	# isp_fw_process is static and may carry no symbol: take the function whose relocations name both
	# apical_process and kthread_should_stop (the firmware loop) and require apical_cmd_process in it
	OD=${OBJDUMP:-mipsel-linux-objdump}
	r=$($OD -dr "$TX_ISP_T20_KO" | awk '/^[0-9a-f]+ </{ if (p && k) { print (c ? "yes" : "no"); n++ } p=k=c=0; next }
		/R_MIPS/ { s=$NF; if (s=="apical_process") p=1; if (s=="kthread_should_stop") k=1; if (s=="apical_cmd_process") c=1 }
		END { if (p && k) print (c ? "yes" : "no") }' | tr '\n' ' ')
	case "$r" in
	"yes "|"yes") ;;
	*) echo "FAIL: $TX_ISP_T20_KO firmware loop references apical_cmd_process: '$r' (want exactly one loop, yes; #1749)"; exit 1 ;;
	esac
fi
echo "check_t20_fw_cmd_poll_1749: ok"
