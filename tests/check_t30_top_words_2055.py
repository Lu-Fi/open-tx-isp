#!/usr/bin/env python3
# check_t30_top_words_2055.py   (Lu-Fi/openimp #2055)
# The T30 stream-on writes no constant over a whole TOP register: 0x40 / 0x44 hold the bypass bits of the tuning, the customer
# block, crop / scaler and mirror, 0x80..0x9c the interrupt routing of the firmware sequence.  Stock ispcore_video_s_stream
# (tx-isp-t30.ko 0xb9ac) writes neither as a whole.  QEMU T30: without the former helper every one of these words holds
# the same value at the end of the stream start.  Allowed: the functions listed below with their stock address.
import re, sys
from t30_host_model import F30, fn

TOP = "0x40 0x44 0x80 0x84 0x88 0x8c 0x90 0x94 0x98 0x9c 0x100 0x10 0x14 0x18 0x110 0x118 0x124".split()
OK = {"apical_custom_initialization": ("0x40", "0x44"), "tx_isp_t30_ispcore_video_start": ("0x100",)}	# 0xfd70, 0xbb00


def whole(t):
	bad = []
	for m in re.finditer(r"^(?:[A-Za-z][^\n;={}]*\*\n|[A-Za-z][^\n;={}]*\b)(\w+)\([^;{}]*\)\n\{\n.*?^\}\n", t, re.M | re.S):
		for w in re.finditer(r"APICAL_WRITE_32\((0x[0-9a-f]+),((?:[^;]|\n)*?)\);", m.group(0)):
			if w.group(1) in TOP and "APICAL_READ_32" not in w.group(2) and w.group(1) not in OK.get(m.group(1), ()) and \
				not re.fullmatch(r"\s*(v|val|value|reg_val)\s*", w.group(2)):
				bad.append("%s: %s" % (m.group(1), w.group(0)[:80]))
	return bad


t = open(F30).read()
b = whole(t)
if b or "restore_linear_irq_pipeline" in t:
	print("\n".join(b)); sys.exit("check_t30_top_words_2055: FAIL")
anchor = "\ttx_isp_t30_start_input_port();\n\n\treturn 0;\n}\n"
assert t.count(anchor) == 1
muts = ("APICAL_WRITE_32(0x40, 0x33242193);", "APICAL_WRITE_32(0x44, top44);", "APICAL_WRITE_32(0x98, 0x00320001);", "APICAL_WRITE_32(0x110, width);")
for m in muts:
	if not whole(t.replace(anchor, "\t" + m + "\n" + anchor)):
		sys.exit("check_t30_top_words_2055: mutant survived: " + m)
s = fn("tx_isp_t30_ispcore_video_start")
for need in ("(APICAL_READ_32(0x18) & ~0x3U) | pattern", "(APICAL_READ_32(0x10) & 0xffff0000U)", "(APICAL_READ_32(0x14) & 0xffff0000U)"):
	if need not in s:
		sys.exit("check_t30_top_words_2055: stock geometry write missing: " + need)
print("check_t30_top_words_2055: PASS (%d/%d mutants fail)" % (len(muts), len(muts)))
