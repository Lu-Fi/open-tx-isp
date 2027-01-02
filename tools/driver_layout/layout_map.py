#!/usr/bin/env python3
"""Write the old -> new map of a chip's driver files (Lu-Fi layout: algo/ core/ input/ chan/, short names).
usage: layout_map.py <repo> <soc> > map.tsv
Rule table is T10/T20; a next chip copies RULES and edits it."""
import os, re, subprocess, sys
repo, soc = sys.argv[1], sys.argv[2]
FW = "ae af awb chan color debug input iqbin irq lsc module noise osdep raw sharp tone tunctl util wdr".split()
CORE = "module ae af awb chan color debug iqbin irq noise raw tone tunctl".split()
EXPLICIT = {  # name (without prefix and extension) -> folder/newname ; who calls it decides
 "fw": "algo/fw", "math": "algo/math", "int": "algo/int", "fsm": "algo/fsm", "kernel": "algo/kernel",
 "ae_max": "algo/ae_max", "osdep_bus": "algo/osdep_bus",
 "core": "core/core", "core_int": "core/int", "module_dev": "core/module_dev", "irq_line": "core/irq_line",
 "osdep_dev": "core/osdep_dev", "osdep_file": "core/osdep_file",
 "input_csi": "input/csi", "input_vic": "input/vic", "input_sensor": "input/sensor",
 "sensor_ctrl": "input/sensor_ctrl", "bridge": "input/bridge", "sinfo": "input/sinfo",
 "chan_node": "chan/node", "osdep_video": "chan/video",
 "osdep": "osdep", "units": "units",   # shared by all: stay in the main folder
}
for t in FW: EXPLICIT.setdefault(t, "algo/" + t)
for t in CORE: EXPLICIT["core_" + t] = "core/" + t
files = subprocess.check_output(["git", "-C", repo, "ls-files", "driver/" + soc], text=True).split()
for f in files:
    m = re.fullmatch(r"driver/%s/tx_isp_%s_([a-z_0-9]+)\.([ch])" % (soc, soc), f)
    if not m: continue
    name, ext = m.groups()
    if name == "osdep" and ext == "c": new = "algo/osdep"
    elif name in EXPLICIT: new = EXPLICIT[name]
    else: sys.exit("no rule for " + f)
    print("%s\tdriver/%s/%s.%s" % (f, soc, new, ext))
for f in files:  # loose non-C files of the main folder
    if re.fullmatch(r"driver/%s/[a-z_]+\.py" % soc, f):
        print("%s\tdriver/%s/algo/%s" % (f, soc, os.path.basename(f)))
