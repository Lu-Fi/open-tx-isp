# openimp #1298 #1530: cuts the live T23 mbus-name function regtrace_t23_raw_pattern (/proc/jz/isp/isp-m0,
# SENSOR OUTPUT RAW PATTERN) into a host C harness; prints "code LCn" (vendor $LC numbering) for 0..65535 + high codes.
import sys
s = open(sys.argv[1]).read()
a = s.index('static const char *regtrace_t23_raw_pattern(uint32_t mbus_code)\n{')
body = s[a:s.index('\n}\n', a) + 3]
if 'regtrace_t23_bayer_from_mbus' in body:   # the pre-#1530 live code (kept checkable for the --mutate run)
    b = s.index('static int regtrace_t23_bayer_from_mbus(uint32_t code, uint32_t *bayer)\n{')
    body = '#include <errno.h>\n' + '\n'.join(l for l in s.split('\n') if l.startswith('#define REGTRACE_V4L2_MBUS_FMT_S')) + \
        '\n' + s[b:s.index('\n}\n', b) + 3] + body
lc = ['BGGR', 'GBRG', 'GRBG', 'RGGB', 'BIGR', 'GRBI', 'GBRI', 'IRBG', 'IBRG', 'RGGI', 'BGGI', 'GRIG', 'GBIG',
      'GIRG', 'SGIBG', 'IGGR', 'IGGB', 'The format of isp input is RGB or YUV422']   # vendor $LC9..$LC26
out = ['#include <stdint.h>', '#include <stdio.h>', '#include <string.h>', body,
       'static const char *lc[] = {%s};' % ', '.join('"%s"' % x for x in lc),
       'static int n(uint32_t v){ const char *p = regtrace_t23_raw_pattern(v); for (int i = 0; i < %d; i++) if (!strcmp(p, lc[i])) return 9 + i; return -1; }' % len(lc),
       'int main(void){ for (uint32_t v = 0; v < 65536; v++) printf("%u %d\\n", v, n(v));',
       ' static const uint32_t hi[] = {0x13001, 0x13100, 0x103300, 0xffff3001, 0x80003012};',
       ' for (unsigned i = 0; i < 5; i++) printf("%u %d\\n", hi[i], n(hi[i])); return 0; }']
open(sys.argv[2], 'w').write('\n'.join(out) + '\n')
