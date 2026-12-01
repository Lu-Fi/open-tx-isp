#!/usr/bin/env python3
"""t41_vic_err_check.py [driver/t41/tx_isp_t41_recovered.c]   (Lu-Fi/openimp#1112)
The T41 VIC error counters must be the stock 13-word block and isp-w02 must read it like stock.
Stock reference: libt41-firmware 1.2.5 tx-isp-t41.ko (SDK ISVP-T41-1.2.5), isp_vic_interrupt_service_routine
0x3784: counter stores 0x3928..0x3dfc into .bss 0x38 + 4*i ("vic_err", 0x34 bytes) per status-0 error bit,
0x3ef8 for status-1 bit 3; isp_vic_frd_show 0x1548 sums the 13 words; dump_isp_vic_frd_open 0x1500 =
single_open_size(.., isp_vic_frd_show, PDE_DATA, 1024).
Checks: (1) the bit -> word table equals the stock stores, (2) the lifted ISR body has no '+ 1' store into a module
parameter / vic_mdma word / vic_cmd_buf / behind an anchor (the #1112 strays), (3) the frd open/fops/show are wired."""
import re, sys
p = sys.argv[1] if len(sys.argv) > 1 else __file__.rsplit('/', 1)[0] + '/../driver/t41/tx_isp_t41_recovered.c'
s = open(p).read()
fail = []
# stock status-0 bit -> vic_err word (from the stores at 0x3928..0x3dfc, in bit order 9..31)
STOCK = {9: 11, 10: 0, 11: 12, 12: 12, 13: 12, 14: 1, 15: 12, 16: 12, 17: 12, 18: 2, 19: 3, 20: 4, 21: 5, 22: 6,
         23: 7, 24: 8, 25: 12, 26: 12, 27: 12, 28: 9, 29: 12, 30: 12, 31: 12}
m = re.search(r't41_vic_err_idx\[32\][^=]*=\s*\{(.*?)\};', s, re.S)
if not m:
    fail.append('t41_vic_err_idx table missing')
else:
    got = {int(a): int(b) for a, b in re.findall(r'\[(\d+)\]\s*=\s*(\d+)', m.group(1))}
    if got != STOCK:
        fail.append('bit -> counter table differs from stock: %s' % sorted(set(got.items()) ^ set(STOCK.items())))
if not re.search(r'static uint32_t t41_vic_err\[13\]', s):
    fail.append('t41_vic_err[13] block missing')
if not re.search(r'if \(active1 & 0x8\)\s*t41_vic_err\[10\]\+\+;', s):
    fail.append('status-1 bit 3 (dma chid ovf) does not count vic_err[10]')
a = s.find('int64_t isp_vic_interrupt_service_routine(uintptr_t a0, uint32_t a1, uint32_t a2)\n{')
body = s[a:s.find('\n}\n', a)] if a >= 0 else ''
if not body:
    fail.append('ISR not found')
if 't41_vic_err[t41_vic_err_idx[b]]++' not in body:
    fail.append('the live ISR path does not count the error bits')
for v in ('ivdc_threshold_line', 'ivdc_mem_line', 'direct_mode', 'vic_mdma_[a-z0-9_]+', 'vic_cmd_buf', 't41_vic_cmd_buf_hi\\[\\d\\]'):
    if re.search(r'\*\(uint32_t \*\)\(\(char \*\)\(\(char \*\)&%s\)\) = .*\+ 1\);' % v, body):
        fail.append('ISR increments %s (stray counter, #1112)' % v)
if re.search(r'\*\(uint32_t \*\)\(\(char \*\)v1 \+ 72\) = ', body):
    fail.append('ISR writes 72 bytes behind an anchor (#1112)')
if not re.search(r'single_open_size\(file, isp_vic_frd_show, PDE_DATA\(inode\), 1024\)', s):
    fail.append('dump_isp_vic_frd_open does not open isp_vic_frd_show (1024) like stock')
for f in ('owner = THIS_MODULE', 'open = dump_isp_vic_frd_open', 'llseek = seq_lseek', 'read = seq_read',
          'release = single_release'):
    if 'isp_vic_frd_fops.' + f not in s:
        fail.append('isp_vic_frd_fops.%s missing' % f)
if not re.search(r'for \(i = 0; i < 13; i\+\+\)\s*sum \+= t41_vic_err\[i\];', s):
    fail.append('isp_vic_frd_show does not sum the 13 counters')
for f in fail:
    print('t41_vic_err_check:', f)
print('t41_vic_err_check: %s' % ('FAIL' if fail else 'ok'))
sys.exit(1 if fail else 0)
