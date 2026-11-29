#!/bin/sh
# check_crosssdk_x1x4.sh [--mutate]   (Lu-Fi/openimp #1042-#1045, beyond vendor, user OK 2026-11-29)
# Host test of the cross-SDK guards, run on the real source text of the driver functions:
#   X1 T40 tisp_code_destroy_tuning_node: no device_destroy/class_destroy when cls == NULL
#   X2 T40 tisp_wdr_interplate: x1 == x0 returns y0 (no SIGFPE); other inputs = vendor arithmetic
#   X3 T40 defog_count_weight35abc: one NULL of the 13 allocations frees the rest and returns -1
#   X4 T23 tisp_msca_init: a failed allocation frees the earlier blocks and returns -ENOMEM
# --mutate removes each guard from the extracted text and requires the matching case to FAIL.
d=$(dirname "$0")/../driver
t=$(mktemp -d) || exit 2
trap 'rm -rf "$t"' EXIT
mut=0; [ "$1" = --mutate ] && mut=1
fn() { # file name-regex : print one function (header line .. first column-0 closing brace)
  awk -v re="$2" '$0 ~ re && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
fail=0
run() { # name  (expects $t/$1.c); mutated variant must not pass
  cc -O1 -Wall -Wno-unused-function -o "$t/$1" "$t/$1.c" 2>"$t/$1.err" || { echo "check_crosssdk_x1x4: $1 does not compile"; head -5 "$t/$1.err"; fail=1; return 1; }
  ( "$t/$1" >"$t/$1.out" 2>&1 ) 2>/dev/null; return $?; }
check() { # name sedexpr(for mutation, applied to the extracted function file $t/<name>.fn)
  n=$1; expr=$2
  build_$n "$t/$n.fn"
  run $n 2>/dev/null; r=$?
  [ $r = 0 ] || { echo "check_crosssdk_x1x4: $n FAILED"; head -5 "$t/$n.out"; fail=1; }
  if [ $mut = 1 ]; then
    sed -e "$expr" "$t/$n.fn" > "$t/$n.mfn"
    cmp -s "$t/$n.fn" "$t/$n.mfn" && { echo "check_crosssdk_x1x4: $n mutation did not change the source"; fail=1; return; }
    build_$n "$t/$n.mfn"; run $n 2>/dev/null; rm=$?
    [ $rm != 0 ] || { echo "check_crosssdk_x1x4: $n mutant SURVIVED"; fail=1; }
  fi; }

# ---- X1 ----
fn "$d/t40/tx_isp_t40_recovered.c" '^int32_t tisp_code_destroy_tuning_node[(]void[)]' > "$t/x1.fn"
build_x1() { cat > "$t/x1.c" <<EOC
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static void *cls; static int major_v; static int dd, cd;
#define major major_v
struct cdev {int x;} tisp_cdev;
static void cdev_del(struct cdev *c) { (void)c; }
static void device_destroy(void *c, uint32_t d) { (void)d; if (!c) { puts("device_destroy(NULL)"); exit(3); } dd++; }
static void class_destroy(void *c) { if (!c) { puts("class_destroy(NULL)"); exit(3); } cd++; }
static void unregister_chrdev_region(uint32_t d, int n) { (void)d; (void)n; }
#include "$1"
int main(void) {
  static int fake; major_v = 5;
  cls = 0; if (tisp_code_destroy_tuning_node() != 0 || major_v != 0 || dd || cd) return 1;
  cls = &fake; major_v = 5; if (tisp_code_destroy_tuning_node() != 0 || dd != 1 || cd != 1 || major_v != 0) return 2;
  return 0; }
EOC
}
check x1 's/if (cls)/if (1)/'
# ---- X2 ----
fn "$d/t40/tx_isp_t40_recovered.c" '^int32_t tisp_wdr_interplate[(]' > "$t/x2.fn"
build_x2() { cat > "$t/x2.c" <<EOC
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include "$1"
static int ref(int x0, int x1, int y0, int y1, int x) { int dx = x1 - x0; return ((y1 - y0) * (x - x0) + (dx >> 1)) / dx + y0; }
int main(void) {
  volatile int z = 0; /* defeat constant folding */
  int xs[][5] = { {0,10,0,100,5}, {10,50,200,40,25}, {100,300,7,7,150}, {1,2,3,4,1}, {20,21,0,1000,20}, {0,64,1000,0,63} };
  unsigned i;
  for (i = 0; i < sizeof xs / sizeof xs[0]; i++)
    if (tisp_wdr_interplate(xs[i][0]+z, xs[i][1], xs[i][2], xs[i][3], xs[i][4]) != ref(xs[i][0], xs[i][1], xs[i][2], xs[i][3], xs[i][4])) return 1;
  if (tisp_wdr_interplate(7+z, 7, 123, 456, 9) != 123) return 2; /* x1 == x0 -> y0 */
  return 0; }
EOC
}
check x2 '/if (dx == 0)/{N;d}'
# ---- X3: the guard block of defog_count_weight35abc (13 allocation results) ----
fn "$d/t40/tx_isp_t40_recovered.c" '^int64_t defog_count_weight35abc[(]' | awk '/BEYOND VENDOR [(]openimp #1044/{p=1} p{print} p&&/return -1;/{getline; print; exit}' > "$t/x3.fn"
build_x3() { cat > "$t/x3.c" <<EOC
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static int freed[16], nfree; static void *ptrs[13];
static void private_kfree(void *p) { if (p) { int i; for (i = 0; i < 13; i++) if (ptrs[i] == p) freed[i]++; nfree++; } }
static int64_t g(int nullidx) {
  static char blk[13][8]; int i; uintptr_t v[13];
  uintptr_t s8, s7, s6, s5, s4, s3, local_140, local_144, local_148, local_14c, local_150, local_154, s2;
  for (i = 0; i < 13; i++) { v[i] = (uintptr_t)blk[i]; ptrs[i] = blk[i]; if (i == nullidx) v[i] = 0; }
  s8=v[0]; s7=v[1]; s6=v[2]; s5=v[3]; s4=v[4]; s3=v[5]; local_140=v[6]; local_144=v[7]; local_148=v[8]; local_14c=v[9]; local_150=v[10]; local_154=v[11]; s2=v[12];
  #include "$1"
  return 1;   /* guard passed: normal path continues */
}
int main(void) {
  int i, k;
  if (g(-1) != 1 || nfree) return 1;             /* all allocated: falls through, nothing freed */
  for (k = 0; k < 13; k++) {
    for (i = 0; i < 13; i++) freed[i] = 0; nfree = 0;
    if (g(k) != -1) return 2;
    for (i = 0; i < 13; i++) if (freed[i] != (i != k)) return 3;   /* every non-NULL block freed once */
  }
  return 0; }
EOC
}
check x3 's/if (!s8 ||/if (0 ||/'
# ---- X4 ----
fn "$d/t23/tx_isp_t23_core.c" '^static int32_t tisp_msca_init[(]' > "$t/x4.fn"
build_x4() { cat > "$t/x4.c" <<EOC
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define ENOMEM 12
static uint32_t mscaHardPar[3], mscaHardParTmp[3], s_msca_width, s_msca_height;
static int nalloc, failat, freed, writes, refresh;
static char pool[3][56];
static void *private_kmalloc(int n, int f) { (void)n; (void)f; return nalloc++ == failat ? NULL : pool[nalloc - 1]; }
static void private_kfree(void *p) { if (p) freed++; }
static void tisp_msca_params_refresh(void) { refresh++; }
static void system_reg_write(int r, int v) { (void)r; (void)v; writes++; }
#include "$1"
int main(void) {
  int k, i;
  nalloc = 0; failat = -1; if (tisp_msca_init(0, 1920, 1080) != 0 || !refresh || !writes || freed) return 1;
  for (i = 0; i < 3; i++) if (mscaHardPar[i] == 0 || mscaHardParTmp[i] != mscaHardPar[i]) return 2;
  for (k = 0; k < 3; k++) {
    nalloc = 0; failat = k; freed = 0; refresh = 0; writes = 0;
    memset(mscaHardPar, 0xff, sizeof mscaHardPar);
    if (tisp_msca_init(0, 1920, 1080) != -ENOMEM) return 3;
    if (freed != k || refresh || writes) return 4;
    for (i = 0; i < 3; i++) if (mscaHardPar[i] != 0 && i < k) return 5;
  }
  return 0; }
EOC
}
check x4 's/if (!par\[i\])/if (0)/'
# memset of NULL in the extracted function is what the vendor does: the mutant must crash (checked via exit status != 0)
[ $fail = 0 ] && echo "check_crosssdk_x1x4: OK"
exit $fail
