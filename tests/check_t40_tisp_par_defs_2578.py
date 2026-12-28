#!/usr/bin/env python3
"""check_t40_tisp_par_defs_2578.py [driver/t40]: every parameter block function that the /dev/tisp dispatch of the debug option
TX_ISP_T40_TISP_PAR=y calls has a definition (Lu-Fi/openimp #2578: the option build did not link)."""
import glob, os, re, sys
d = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "driver", "t40")
text = "".join(open(p, encoding="utf-8", errors="replace").read() for p in sorted(glob.glob(d + "/*.[ch]") + glob.glob(d + "/*.inc")))
names = sorted(set(re.findall(r"^    case 0x[0-9a-f]+: (tisp_\w+)\(", text, re.M)))
bad = [n for n in names if not re.search(r"^[a-z][^;\n=]*\b%s\([^;{]*\)\s*\n\{" % n, text, re.M)]
if len(names) < 20:
    bad.append("only %d calls found" % len(names))
print("check_t40_tisp_par_defs_2578: " + ("no definition: " + ", ".join(bad) if bad else "ok, %d functions" % len(names)))
sys.exit(bool(bad))
