#!/usr/bin/env python3
"""check_tests_wired_1918.py [--mutate]   (Lu-Fi/openimp #1918)
Every tests/*.sh and tests/*.py must be named by the Makefile, a tests/*.mk, build_local.sh, .github or another test
script (stem match, the script itself does not count), else it is a guard that never runs.  Scripts that are tools and
not checks are listed in NOT_CHECKS with the reason.  Fails on a new unwired script and on a stale NOT_CHECKS entry.
--mutate: a new unwired check_*.sh in a copy must fail; an unlisted wired one must pass; a stale entry must fail."""
import glob
import os
import sys
import tempfile
import shutil

NOT_CHECKS = {
    "mutant_audit.sh": "manual stale-mutant audit tool, runs every --mutate recipe (not part of make check)",
}


def scan(tdir):
    root = os.path.dirname(os.path.abspath(tdir))
    corpus = {}
    srcs = [os.path.join(tdir, "Makefile"), os.path.join(root, "build_local.sh")]
    srcs += glob.glob(os.path.join(tdir, "*.mk")) + glob.glob(os.path.join(tdir, "*.sh")) + glob.glob(os.path.join(tdir, "*.py"))
    srcs += [p for p in glob.glob(os.path.join(root, ".github", "**", "*"), recursive=True) if os.path.isfile(p)]
    for p in srcs:
        if os.path.isfile(p):
            corpus[p] = open(p, errors="ignore").read()
    un = []
    for p in sorted(glob.glob(os.path.join(tdir, "*.sh")) + glob.glob(os.path.join(tdir, "*.py"))):
        b = os.path.basename(p)
        stem = b.rsplit(".", 1)[0]
        if not any(stem in t for q, t in corpus.items() if q != p and os.path.basename(q) != "check_tests_wired_1918.py"):
            un.append(b)
    return un


def verdict(tdir, quiet=False):
    un = scan(tdir)
    bad = 0
    for b in un:
        if b not in NOT_CHECKS:
            quiet or print("check_tests_wired_1918: FAIL %s is named by no Makefile target, build script or other test (never runs)" % b)
            bad = 1
    for b in NOT_CHECKS:
        if b not in un:
            quiet or print("check_tests_wired_1918: FAIL NOT_CHECKS entry %s is wired or gone: drop it from the list" % b)
            bad = 1
    return bad


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    if verdict(here):
        return 1
    if "--mutate" in sys.argv:
        w = tempfile.mkdtemp(prefix="wired1918.")
        try:
            t = os.path.join(w, "tests")
            os.mkdir(t)
            for f in glob.glob(os.path.join(here, "*.sh")) + glob.glob(os.path.join(here, "*.py")) + glob.glob(os.path.join(here, "*.mk")) + [os.path.join(here, "Makefile")]:
                shutil.copy(f, t)
            ok = 1
            for extra in ("build_local.sh",):
                if os.path.exists(os.path.join(here, "..", extra)):
                    shutil.copy(os.path.join(here, "..", extra), w)
            if os.path.isdir(os.path.join(here, "..", ".github")):
                shutil.copytree(os.path.join(here, "..", ".github"), os.path.join(w, ".github"))
            open(os.path.join(t, "check_zz_unwired_1918.sh"), "w").write("#!/bin/sh\nexit 0\n")
            if verdict(t, True) != 1:
                print("check_tests_wired_1918: MUTANT SURVIVED: a new unwired check script passes")
                ok = 0
            with open(os.path.join(t, "Makefile"), "a") as f:
                f.write("\nzz_wired:\n\tsh ./check_zz_unwired_1918.sh\n")
            if verdict(t, True) != 0:
                print("check_tests_wired_1918: MUTANT SURVIVED/false alarm: a wired script fails")
                ok = 0
            os.remove(os.path.join(t, "check_zz_unwired_1918.sh"))
            open(os.path.join(t, "check_zz2_1918.sh"), "w").write("#!/bin/sh\nexit 0\n")
            with open(os.path.join(t, "Makefile"), "a") as f:
                f.write("\nzz2:\n\tsh ./check_zz2_1918.sh\n")
            # a script that only names itself does not count as wired
            open(os.path.join(t, "check_zz3_1918.sh"), "w").write("#!/bin/sh\n# check_zz3_1918.sh\nexit 0\n")
            if verdict(t, True) != 1:
                print("check_tests_wired_1918: MUTANT SURVIVED: a self-naming script counts as wired")
                ok = 0
            os.remove(os.path.join(t, "check_zz3_1918.sh"))
            os.remove(os.path.join(t, "mutant_audit.sh"))
            if verdict(t, True) != 1:
                print("check_tests_wired_1918: MUTANT SURVIVED: a stale NOT_CHECKS entry passes")
                ok = 0
            if not ok:
                return 1
        finally:
            shutil.rmtree(w, ignore_errors=True)
    print("check_tests_wired_1918: ok (%d scripts, all wired)" % len(glob.glob(os.path.join(here, "*.sh")) + glob.glob(os.path.join(here, "*.py"))))
    return 0


sys.exit(main())
