#!/bin/sh
# check_t32_mut_verdict_2677.sh: a mutant cut off by the time limit is no detection (openimp #2677).
# Fake mutants: one is slow only on the first run (load) and then exits 0 = must be NOT detected;
# one never ends = crash-only list; one exits 1 = clean detection, nothing listed.
H=$(cd "$(dirname "$0")" && pwd)/t32_oracle
. "$H/mut_verdict.sh"
w=$(mktemp -d "${TMPDIR:-/tmp}/mutv.XXXXXX") || exit 1
trap 'rm -rf "$w"' EXIT
NAME=selftest; bad=0
printf '#!/bin/sh\nif [ ! -e %s/seen ]; then touch %s/seen; sleep 5; fi\nexit 0\n' "$w" "$w" > "$w/slowonce"
printf '#!/bin/sh\nsleep 5\n' > "$w/hang"
printf '#!/bin/sh\nexit 1\n' > "$w/detect"
chmod +x "$w/slowonce" "$w/hang" "$w/detect"
r=$(mut_run 1 "$w/slowonce"); [ "$r" = 124 ] || { echo "check_t32_mut_verdict_2677: first run rc $r, want 124"; bad=1; }
m=$w/m; mkdir "$m"
for n in slowonce hang detect; do printf '%s\nmut %s\n' "$w/$n" "$n" > "$m/$n.slow"; done
mut_settle "$m" 2
[ -s "$m/slowonce.msg" ] || { echo "check_t32_mut_verdict_2677: a mutant that only hit the limit under load counted as detected"; bad=1; }
[ -s "$m/hang.crash" ] || { echo "check_t32_mut_verdict_2677: a mutant that never ends is not listed"; bad=1; }
[ ! -e "$m/detect.msg" ] && [ ! -e "$m/detect.crash" ] || { echo "check_t32_mut_verdict_2677: clean detection was listed"; bad=1; }
ls "$m"/*.slow >/dev/null 2>&1 && { echo "check_t32_mut_verdict_2677: .slow left over"; bad=1; }
# run.sh must route rc 124 through mut_settle, not count it
grep -q 'mut_settle "\$M"' "$H/run.sh" && grep -q '\.slow' "$H/run.sh" || { echo "check_t32_mut_verdict_2677: run.sh does not settle slow mutants"; bad=1; }
[ "$bad" = 0 ] && echo "check_t32_mut_verdict_2677: ok"
exit "$bad"
