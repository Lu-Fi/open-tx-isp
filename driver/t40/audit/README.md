# driver/t40/audit

- `adr_gap.md`, `ysp_gap.md`: notes on T40 ADR / YSP gaps.
- `removed_unreachable.tsv`: lifted functions of `tx_isp_t40_recovered.c` removed because no build variant reaches them
  (openimp #539, de-lift worker W): name, vendor address (tx-isp-t40.ko e64d88e9), source lines, class, detail.
  Classes: a = own helper / compiler-copy name of a live replacement, c = the vendor reaches it only through functions
  that are dead in ours too, d = the vendor does not reach it either (or it is not in the vendor ko).  Class b (a vendor
  caller is live in ours: possible feature gap) is never removed; that list is openimp #1384.  The commit that added a
  row removed the function; restore with `git show <commit>^:driver/t40/tx_isp_t40_recovered.c`.

Proof used for the removal batches:
1. Reachability: reference graphs (relocations from data / init / exit / ksymtab / param sections, and every name the
   other T40 units use, as roots) of -fno-inline builds of the default and the all-options variant (BRINGUP_PARAMS,
   DEBUG_PROC, TISP_PAR, V4L2, LOAD_STATS).  A function reachable in either stays, as does every name a T40 test, tool,
   oracle, guard or other T40 file uses (dead-text baselines such as tests/lifted_ptr_scale_baseline.txt excepted: their
   rows go with the function), and every function kept code still references (compile errors / new undefined symbols in
   both builds put it back; static data used only by `la` asm keeps `__attribute__((used))`).
2. Both trees compiled with -fno-toplevel-reorder -fno-section-anchors and compared per function after normalising
   relocations (string labels to bytes, section addends to the covering data symbol): every kept function identical in
   the default and the all-options build, no kept data symbol changes size, no new undefined symbols; full
   `make -C tests check` green.
