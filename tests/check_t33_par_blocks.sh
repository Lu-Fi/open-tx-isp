#!/bin/sh
# check_t33_par_blocks.sh (openimp #1924): tests/t33_binoracle/par_blocks.sh must report every way a parallel block
# run can lose a result: a failing block, a block without a PASS / SKIP line, a doubled name, an empty list, and must
# pass (in input order) when every block passes or skips; its own variables must not reach the blocks (RUN
# is a block conf key: the first version exported it and 172 of 174 blocks ended with rc 127).  A fake block runner, no oracle work.
H=$(cd "$(dirname "$0")" && pwd); P=$H/t33_binoracle/par_blocks.sh; n=check_t33_par_blocks
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cat > "$T/fake.sh" <<'F'
#!/bin/sh
# run.sh reads RUN (and sets W, H, B, ...) itself: the runner must not leak such names into the block environment
# (the test starts par_blocks.sh without them: a caller such as check_changed.sh may export some)
[ -z "$RUN$W$H$B$J" ] || { echo "t33_binoracle $1: FAIL runner variable leaked into the block environment"; exit 1; }
case $1 in bad) echo "t33_binoracle $1: FAIL"; exit 1;; quiet) exit 0;; liar) echo "t33_binoracle other: PASS"; exit 0;; skip) echo "t33_binoracle $1: SKIP (x)"; exit 0;; slow) sleep 1;; esac
echo "t33_binoracle $1: PASS"
F
chmod +x "$T/fake.sh"
t() { want=$1; shift; printf "$1" | env -u RUN -u W -u H -u B -u J T33_BLOCKS_JOBS=${2:-4} sh "$P" "$T/fake.sh" > "$T/o" 2> "$T/e"; rc=$?; [ $rc = "$want" ] || { echo "$n: FAIL list '$1' jobs ${2:-4}: rc $rc, want $want"; cat "$T/o" "$T/e"; exit 1; }; }
t 0 'slow\na\nskip\nb\n'
[ "$(grep -c . "$T/o")" = 5 ] && [ "$(sed -n 1p "$T/o")" = "t33_binoracle slow: PASS" ] && [ "$(sed -n 4p "$T/o")" = "t33_binoracle b: PASS" ] || { echo "$n: FAIL logs not in input order"; cat "$T/o"; exit 1; }
grep -q "4 of 4 blocks passed" "$T/o" || { echo "$n: FAIL count line"; exit 1; }
[ "$(grep -c "^t33_binoracle blocks: [a-z]* rc 0 [0-9]* s$" "$T/e")" = 4 ] || { echo "$n: FAIL progress lines (stderr)"; cat "$T/e"; exit 1; }
t 0 'a\nb\n' 1
t 1 'a\nbad\nb\n'
grep -q "^t33_binoracle b: PASS" "$T/o" || { echo "$n: FAIL the blocks after a failing one did not run"; exit 1; }
t 1 'a\nquiet\n'
t 1 'a\nliar\n'
t 1 'a\na\n'
t 1 ''
t 1 'a\n' 0
t 1 'a\n' x
echo "$n: OK (9 cases, clean block environment)"
