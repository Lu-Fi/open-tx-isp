# make -C tests check-par

`check-par` runs the same tests and targets as `check` (CHECK_TESTS, CHECK_TARGETS, the NOT REGISTERED scan,
the oracle SKIP note) `CHECK_JOBS` at a time (default 8), with the same `TEST_TIMEOUT`. `check` is unchanged.

- One build step first: `make -j$(CHECK_JOBS) -k $(CHECK_TESTS)`.
- Each item runs through `tests/check_par_one.sh`, output goes to its own temp file; after the run all outputs
  are printed in the order `check` uses (sorted tests, then CHECK_TARGETS), so logs diff cleanly.
- Same summary lines (`==== check summary: N passed, M failed`, `passed:`, `skipped:`, `FAILED:`) and exit code
  (1 on any failure, 0 otherwise). A runner that died without a result counts as failed (`name(norun)`).
- `SERIAL_TESTS` (Makefile variable, space separated tests/targets) run one by one after the parallel part.
  Put a test there when it uses a fixed temp/output path, fixed port, git stash/worktree, or writes into the
  source tree. Scan done 2026-12-13: all recipes use `$$$$` or `mktemp` for temp files; no such test found, so the
  list is empty. Any test that differs between `check` and `check-par` in 3 repeated runs goes into the list.
- `-j` of the caller is ignored (MAKEFLAGS is dropped for the items); use `CHECK_JOBS=N`.
- Longest first (openimp #2349): the parallel part starts the items listed in `CHECK_DURATIONS`
  (default `check_durations.txt`, lines `<seconds> <name>`) first, longest first; every other item follows in
  the usual order (`check_par_order.sh` prints every item exactly once). Only the start order changes: the
  output order, the summary and the exit code stay the same. `CHECK_DURATIONS=` gives the plain order.
  Refresh the list with `make -C tests check-par CHECK_DURATIONS_OUT=/abs/path/durations.txt` (seconds of every
  item, longest first) and keep the items of >= 5 s.
