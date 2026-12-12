# driver/t41/audit

- `binary_audit.*`: generated size/name inventory of the lifted T41 unit against the vendor tx-isp-t41.ko (historic; rows of
  removed functions are not regenerated).
- `removed_unreachable.tsv`: lifted functions removed because no build variant reaches them (openimp #1293): name, vendor
  address, source lines, class (t41-unreachable classification: a = live replacement, c = only under other unreachable
  code, d = no reference).  The commit that added a row removed the function; restore with
  `git show <commit>^:driver/t41/tx_isp_t41_recovered.c`.

Proof used for the removal batches:
1. Reachability: reference graphs (relocations from data / init / exit / ksymtab / param sections and other T41 units as
   roots) of -fno-inline builds of the default and the all-options variant (BRINGUP_PARAMS, V4L2, LOAD_STATS, TRACE,
   TMO_SELFTEST, AE_TUNE_DUMP); a function reachable in any of them stays, as does every name a T41 test, tool, oracle
   config, guard or other T41 file uses, and every function still referenced from kept code.
2. Batches 1-2: check-soc against clean origin/next - all kept functions byte-identical, only ONLYOLD.
3. From batch 3 the data layout may shift: both trees are compiled with -fno-toplevel-reorder -fno-section-anchors
   (statics in source order) and compared per function after normalising relocations to (symbol, offset) - string labels
   to their bytes, section-relative addends to the covering data symbol, compiler-numbered labels (CSWTCH.N) by name -
   (audit/delift-x/pinned.sh + normcmp.py, after worker Z's cs_pinned.sh): every kept function identical, no kept data
   symbol changes size, no new undefined symbols in the default and BRINGUP builds, all-options build compiles, full
   `make -C tests check` green.
