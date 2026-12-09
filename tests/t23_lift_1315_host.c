/* Host test of the #1315 fixes in the lifted T23 tisp_*_param_array_get/set functions. The model
 * (t23_lift_1315_model.h) was generated from the vendor tx-isp-t23.ko (ISVP SDK pike) by a symbolic walk of the
 * disassembly: every memcpy of the function with destination, source and size. get: copy(base + byte offset <- array),
 * *counter ends at the sum; set: copy(array <- input + byte offset). Pointers live in the low 2 GB (MAP_32BIT)
 * because the lifted code keeps them in uint32_t. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

struct vm_row { const char *kind, *sym; int off, size; };
struct vm_fn { const char *name; void *fn; const struct vm_row *rows; unsigned n; uint32_t final; int is_get; };

static struct { void *d; const void *s; unsigned n; } mlog[1024]; static unsigned nm;
static void *rec_memcpy(void *d, const void *s, unsigned long n)
{
    if (nm < 1024) { mlog[nm].d = d; mlog[nm].s = s; mlog[nm].n = n; nm++; }
    return memcpy(d, s, n);
}
#define memcpy rec_memcpy
#define X(s, n) char s[n] __attribute__((aligned(8)));
#include "t23_lift_1315_model.h"
VM_SYMS
#undef X
/* stubs for what the cut-out functions touch besides the arrays */
char tparams[0x40000] __attribute__((aligned(8)));
int32_t tisp_sdns_all_reg_refresh(uint32_t a) { return 0; }
int32_t tisp_dmsc_all_reg_refresh(uint32_t a) { return 0; }
int32_t tisp_mdns_all_reg_refresh(uint32_t a) { return 0; }
int32_t tisp_mdns_reg_trigger(uint32_t a) { return 0; }
#include "t23_1315_fn.inc"
#undef memcpy
#define X(s, n) {#s, s},
static const struct { const char *n; void *p; } symtab[] = { VM_SYMS {0, 0} };
#undef X
static const struct vm_fn fns[] = { VM_TABLE };

static void *symaddr(const char *n) { unsigned i; for (i = 0; symtab[i].n; i++) if (!strcmp(symtab[i].n, n)) return symtab[i].p; fprintf(stderr, "no symbol %s\n", n); assert(0); return 0; }

int main(void)
{
    unsigned f, i, bad = 0;
    for (f = 0; f < sizeof(fns) / sizeof(fns[0]); f++) {
        const struct vm_fn *m = &fns[f];
        unsigned char *buf = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
        uint32_t *cnt = (uint32_t *)(buf + 0x80000);
        unsigned ncopy = 0, fail = 0;
        assert(buf != MAP_FAILED);
        memset(buf, 0x5a, 1 << 20);
        nm = 0;
        if (m->is_get) { *cnt = 0x1234; ((int32_t (*)(uint32_t, uint32_t, uintptr_t))m->fn)(0, (uint32_t)(uintptr_t)buf, (uintptr_t)cnt); }
        else ((int32_t (*)(uint32_t, uint32_t))m->fn)(0, (uint32_t)(uintptr_t)buf);
        for (i = 0; i < m->n; i++) if (!strcmp(m->rows[i].kind, "copy")) ncopy++;
        if (nm != ncopy) { printf("FAIL %s: %u memcpy calls, vendor %u\n", m->name, nm, ncopy); bad++; continue; }
        {
            unsigned c = 0;
            for (i = 0; i < m->n; i++) {
                const struct vm_row *r = &m->rows[i];
                void *arr, *io;
                if (strcmp(r->kind, "copy")) continue;
                arr = symaddr(r->sym); io = buf + r->off;
                if (mlog[c].n != (unsigned)r->size || (m->is_get ? (mlog[c].d != io || mlog[c].s != arr) : (mlog[c].d != arr || mlog[c].s != io))) {
                    if (!fail) printf("FAIL %s: copy %u (%s +%d, %d bytes): got d=%p s=%p n=%u\n", m->name, c, r->sym, r->off, r->size, mlog[c].d, mlog[c].s, mlog[c].n);
                    fail++;
                }
                c++;
            }
        }
        if (m->is_get && *cnt != m->final) { if (!fail) printf("FAIL %s: counter %u, vendor %u\n", m->name, *cnt, m->final); fail++; }
        if (fail) bad++;
        munmap(buf, 1 << 20);
    }
    printf("%s: %u of %zu functions differ from the vendor model\n", bad ? "FAIL" : "PASS", bad, sizeof(fns) / sizeof(fns[0]));
    return bad != 0;
}
