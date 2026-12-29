#!/usr/bin/env python3
"""ko_emu fast counting vs the exact per-instruction hook (openimp #1670).

ko_emu_fast_1670.py KO [KO ..] [--fns N] [--cases C] [--seed S] [--cap M]
Calls N random STT_FUNC symbols of each module C times with random words / heap buffers, once in a KoEmu with the
per-instruction hook (exact_insns=True) and once in the default fast KoEmu, and requires the same Result
(v0, v1, writes, insns, stop) and the same module .data/.bss afterwards.  Only on a CPU exception (UcError, e.g.
an unaligned access) Unicorn loses the PC: there the fast insns may also count the rest of the faulting block.  A small --cap drives runs into the
instruction cap, random pointers into faults and kernel imports into stub stops, so every exit path is compared.
Also the relocated module image (fast SHT_REL path vs the pyelftools path), stubs and symbols must be equal.
Exit 1 on any difference."""
import argparse, os, random, sys
sys.path.insert(0, os.environ.get("KO_EMU_DIR") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools", "ko_emu"))
from ko_emu import KoEmu  # noqa: E402

ap = argparse.ArgumentParser(); ap.add_argument("ko", nargs="+")
ap.add_argument("--fns", type=int, default=60); ap.add_argument("--cases", type=int, default=4)
ap.add_argument("--seed", type=int, default=1670); ap.add_argument("--cap", type=int, default=200_000)
a = ap.parse_args()
bad = tot = 0; kinds = {}
for ko in a.ko:
    X = KoEmu(ko, max_insns=a.cap, exact_insns=True, fresh_after_fetch=True); F = KoEmu(ko, max_insns=a.cap, exact_insns=False, fresh_after_fetch=True)
    assert X._fast is False and F._fast is True
    import ko_emu as K
    if X.read(K.BASE, X.end - K.BASE) != F.read(K.BASE, F.end - K.BASE) or X.stubs != F.stubs or X.symaddr != F.symaddr:
        print("DIFF %s: relocated image / stubs / symbols differ (fast _relocate_rel vs _relocate_slow)" % os.path.basename(ko)); sys.exit(1)
    st = X.elf.get_section_by_name(".symtab")
    fns = sorted({s.name for s in st.iter_symbols() if s["st_info"]["type"] == "STT_FUNC" and s["st_shndx"] != "SHN_UNDEF"
                  and s.name in X.symaddr and not s.name.startswith(("init_module", "cleanup_module"))})
    rnd = random.Random("%s:%d" % (os.path.basename(ko), a.seed)); pick = rnd.sample(fns, min(a.fns, len(fns)))
    # the 4 most referenced module functions (relocations against a defined STT_FUNC: the modules use -mlong-calls)
    # become NOP stubs on both sides (stubname on a module address: the fast mode hooks that address only)
    from elftools.elf.relocation import RelocationSection
    fa = {X.symaddr[f]: f for f in fns}; cnt = {}; syms = list(st.iter_symbols())
    for sec in X.elf.iter_sections():
        if isinstance(sec, RelocationSection):
            for r in sec.iter_relocations():
                s_ = syms[r["r_info_sym"]]
                if r["r_info_type"] == 6 and s_["st_info"]["type"] == "STT_FUNC" and X.symaddr.get(s_.name) in fa:
                    cnt[X.symaddr[s_.name]] = cnt.get(X.symaddr[s_.name], 0) + 1
    nops = sorted(cnt, key=lambda x: (-cnt[x], x))[:4]
    for tg in nops:
        for e in (X, F): e.stubname[tg] = "nop_" + fa[tg]; e.hle["nop_" + fa[tg]] = lambda e: 0
    pick = [fa[tg] for tg in nops] + pick        # called directly too: the stub on the entry must answer (1 insn, v0 0)
    wr = [(b, X.elf.get_section(i)["sh_size"]) for i, b in X.secbase.items() if X.elf.get_section(i)["sh_flags"] & 1]
    for fn in pick:
        for c in range(a.cases):
            bufs = [bytes(rnd.getrandbits(8) for _ in range(256)) for _ in range(3)]
            words = [rnd.choice((0, 1, 2, 7, 64, 255, 1000, 0x7fffffff, rnd.getrandbits(32), rnd.randrange(16))) for _ in range(6)]
            res = []
            if os.environ.get("KTRACE"): print("CALL", fn, c, flush=True)
            for e in (X, F):
                e.heap_reset(); ptr = [e.alloc(256, b) for b in bufs]
                args = [ptr[i % 3] if (c + i) % 3 == 0 else words[i] for i in range(6)]
                r = e.call(fn, *args[:4], stack_args=args[4:])
                res.append((r, [e.read(b, n) for b, n in wr]))
            tot += 1; k = "stop" if res[0][0].stop else "ret"
            if res[0][0].insns >= a.cap: k = "cap"
            kinds[k] = kinds.get(k, 0) + 1
            x, f = res[0][0], res[1][0]
            if x.stop and x.stop.endswith(")") and "UC_ERR_" in x.stop and f._replace(insns=x.insns) == x and res[0][1] == res[1][1] \
                    and x.insns <= f.insns < x.insns + 1024:
                kinds["cpu-exc"] = kinds.get("cpu-exc", 0) + 1      # PC is lost on a CPU exception: the rest of that block counts
            elif res[0] != res[1]:
                bad += 1
                if bad <= 10:
                    print("DIFF %s %s case %d: exact insns %d stop %s v0 %#x | fast insns %d stop %s v0 %#x | data %s" % (
                        os.path.basename(ko), fn, c, x.insns, x.stop, x.v0, f.insns, f.stop, f.v0, res[0][1] == res[1][1]))
print("ko_emu_fast_1670: %d calls (%s), %d differ" % (tot, " ".join("%s %d" % kv for kv in sorted(kinds.items())), bad))
sys.exit(1 if bad or not tot else 0)
