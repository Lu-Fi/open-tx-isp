#!/bin/sh
# check_fixed_toolchain_1764.sh [--mutate]   (openimp #1764)
# tools/ and tests/ must not name one fixed thingino-out build dir (e.g. .../thingino-out/<board>/host/bin/...): build
# dirs get cleaned up, and the oracle then dies with FileNotFoundError (t41_wdr_fusion_1407_oracle, 2026-12-22).
# Use MIPS_OBJDUMP / T40_CC from the environment or a glob over thingino-out/*/.
H=$(cd "$(dirname "$0")" && pwd); R=$H/..
scan() { grep -rnE 'thingino-out/[A-Za-z0-9_.-]+/(host|build|per-package|images)/' "$@" 2>/dev/null; }
hit=$(scan "$R/tools" "$R/tests")
[ -z "$hit" ] || { echo "check_fixed_toolchain_1764: fixed thingino-out build dir:"; echo "$hit" | head -5; exit 1; }
if [ "$1" = "--mutate" ]; then
	T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
	echo 'OD = "/mnt/NVMe/git/thingino-out/''abus-aperto-imp/host/bin/mipsel-linux-objdump"' > "$T/m.py"
	scan "$T" >/dev/null || { echo "check_fixed_toolchain_1764: mutant survived"; exit 1; }
	echo "check_fixed_toolchain_1764: 1/1 mutant killed"
fi
echo "check_fixed_toolchain_1764: ok"
