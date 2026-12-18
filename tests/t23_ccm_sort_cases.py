#!/usr/bin/env python3
"""t23_ccm_sort_cases.py [N] [SEED]: deterministic states for the T23 tisp_ccm_sort_ct_list oracle (openimp #1531;
tools/ko_emu/oracle_t23_ccm_sort.py, tests/t23_ccm_sort_check.sh).  One case per line: the four CT words.  Mix of
tuning-like lists (1000..10000 K, sorted / shuffled / with duplicates), values on and around the 1024 * (k + 1) floors
and the 400 K neighbour distance, words above 16 bits (the swap cuts the displaced value to 16 bits) and full 32-bit
words (unsigned compares, wrap of the +400 / -402 arithmetic)."""
import random, sys

def mkcase(rnd, k):
    ch = rnd.choice; r = rnd.randrange
    kind = k % 8
    if kind == 0: c = sorted(r(1000, 10000) for _ in range(4))
    elif kind == 1: c = [r(1000, 10000) for _ in range(4)]
    elif kind == 2: c = [1024 * (i + 1) + ch([-2, -1, 0, 1, 2, r(-500, 500)]) for i in range(4)]; rnd.shuffle(c)
    elif kind == 3:
        b = r(0, 9000); c = [b]
        for _ in range(3): c.append(c[-1] + ch([0, 1, 399, 400, 401, 402, 403, r(0, 900)]))
        if r(0, 2): rnd.shuffle(c)
    elif kind == 4: c = [ch([r(0, 1 << 16), r(1 << 16, 1 << 20), r(0, 5000)]) for _ in range(4)]
    elif kind == 5: c = [ch([0, 1, 0x7fffffff, 0x80000000, 0xffffffff, 0xfffffe6e, 0xffff, 0x10000, r(0, 1 << 32)]) for _ in range(4)]
    elif kind == 6: v = r(0, 6000); c = [v, v, ch([v, v + 400]), ch([v, r(0, 6000)])]
    else: c = [r(0, 1 << 32) for _ in range(4)]
    return [x & 0xffffffff for x in c]

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n): yield mkcase(rnd, k)

if __name__ == "__main__":
    a = sys.argv[1:]; n = int(a[0]) if a else 2000; seed = int(a[1]) if len(a) > 1 else 1531
    for c in cases(n, seed): print(" ".join(str(x) for x in c))
