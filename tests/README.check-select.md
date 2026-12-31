# Content selection in check-par

`make -C tests check-par CHECK_SEL=select CHECK_SEL_STORE=<file>` leaves out a vendor oracle or a mutant run when a green,
not skipped run of exactly the same inputs is on record. Without `CHECK_SEL` everything runs. All ordinary tests always run.
Only the full-check path of the merge queue sets it. `CHECK_SEL=record` runs everything and writes records (weekly run,
before a release).

Units that can be left out: the classes in `select_classes.txt` (now: `CHECK_TARGETS` named `*_oracle`, listed in `ORACLES`,
or with `--mutate` in their recipe). Every other unit always runs. Records hold for every machine (P52, workstation, rented server) whose
compiler, libraries, tools and environment are the recorded ones; on another image the units run once and get their own record.

What is an input
- Every unit that runs is traced with strace. Inputs are all files it opened or executed (sources, headers, conf, scripts,
  reference data, compiler, libraries), the listing of every directory it read, and every path it looked for and did not
  find (a new header that shadows another one counts). Python lists its script directory for every import: when no script the
  unit read lists directories itself, only names that would shadow an imported module count from that listing.
- The recipe with all variables expanded (`make -Bn <unit>`), so a flag change counts and another target's line in the
  Makefile does not. Exports, shell settings, includes and the `check-par` recipe count for every unit.
- The environment without the names in `VOLATILE`, the files `unit_select.py`, `check_par_one.sh`, `skip_detect.sh`, and
  the files named in `CHECK_SEL_EXTRA` (the merge queue names the scripts that set the oracle environment).
- A product of another unit brings all inputs of the unit that made it (traced `t32_oracle` units build their own reference objects).
- Tree paths and the per-tree object directory of the oracle environment are stored without their position.

When a unit runs (fail-closed): no record, any input differs, record damaged (its id is the hash of its content) or older
than 14 days, strace not usable, an input that cannot be resolved, that changed during the run or that an untraced step made.
No record is written for a red or skipped unit.

Log
- `CHECK-SELECTED <unit> <first input that differs>`: why it runs. `CHECK-NORECORD <unit> <reason>`: ran, not recorded.
- `ORACLE-RES <unit> unchanged <record>` and `==== check unchanged: N unchanged, ... proven by: <run> (N)`. These units are in
  neither the passed nor the skipped count.
- `UNITREC` lines: the records of this run.

Gate: `unit_select.py verify STORE LOG TREE` refuses a log with a left-out unit that has no valid record, or whose recorded
tree and reference files are not those of TREE. `unit_select.py ingest STORE LOG RUN TREEHASH` is the only way into the store
and takes only a finished full-check log bound to that tree. An older gate does not know the state `unchanged` and reports
the units as lost coverage.

Not seen by the trace: the kernel, the CPU, `/proc`, `/sys`, the clock, and data that arrives without opening a file.

Selftest: `unit_select_selftest`.
