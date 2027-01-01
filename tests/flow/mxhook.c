/* mxhook.c: the MXU2 instructions of a T32 / T33 module in the emulator, as a hook in C.  A T32 frame has 270000 of them, 13 s
 * with the hook of tools/ko_emu/mxu2_uc.py.  That file still decodes the words (cam32.py, class Fast) and tests/t32_oracle/mxu2/t32_mxu2.h
 * holds what each one does; here is only what lies between them and Unicorn. */
#include <stdio.h>
#include "../t32_oracle/mxu2/t32_mxu2.h"
struct ent { int32_t kind, op, es, d, s, t, r, imm; };	/* one per code word; kind: enum below, 0 = not ours */
enum { NONE, OP3, SHI, AND, OR, BSEL, SHUF, Z, MF, MT, REPI, INSF, LI, LOAD, STORE, LOADX, STOREX, SRLRI, MINU, BAD };
typedef void uc;
int (*reg_read)(uc *, int, void *), (*reg_write)(uc *, int, const void *), (*mem_read)(uc *, uint64_t, void *, uint64_t),
	(*mem_write)(uc *, uint64_t, const void *, uint64_t), (*emu_stop)(uc *);
int R0;				/* Unicorn's number of $0 */
struct mod { struct ent *tab; uint32_t lo, n; mx_v vr[33]; uint64_t count; };

static uint32_t g(uc *u, int r) { uint32_t v = 0; reg_read(u, R0 + r, &v); return v; }
static uint32_t ph(uint32_t a) { return a >= 0x80000000u && a < 0xc0000000u ? a & 0x1fffffff : a; }

static int run(uc *u, struct mod *m, const struct ent *e)
{
	mx_v *v = m->vr;
	uint32_t a = 0, x;

	m->count++;
	if (e->kind >= LOAD && e->kind <= STOREX)
		a = ph(g(u, e->s) + (e->kind >= LOADX ? g(u, e->t) : (uint32_t)e->imm));
	switch (e->kind) {
	case OP3: mx_3r(v, e->op, e->es, e->d, e->s, e->t); return 1;
	case SHI: mx_shi(v, e->op, e->es, e->d, e->s, e->imm); return 1;
	case AND: mx_andv(v, e->d, e->s, e->t); return 1;
	case OR: mx_orv(v, e->d, e->s, e->t); return 1;
	case BSEL: mx_bselv(v, e->d, e->s, e->t, e->r); return 1;
	case SHUF: mx_shufv(v, e->d, e->s, e->t, e->r); return 1;
	case Z: mx_2rz(v, e->op, e->es, e->d, e->s); return 1;
	case MF: mx_mfcpu(v, e->es, e->d, g(u, e->s)); return 1;
	case MT: x = mx_mtcpu(v, e->es, e->s, e->imm, e->op); if (e->d) reg_write(u, R0 + e->d, &x); return 1;
	case REPI: mx_repi(v, e->es, e->d, e->s, e->imm); return 1;
	case INSF: mx_insfmxu(v, e->es, e->d, e->s, e->imm); return 1;
	case LI: mx_li(v, e->es, e->d, e->imm); return 1;
	case SRLRI: mx_mfcpu(v, e->es, 32, (uint32_t)e->imm); mx_3r(v, MX_SRLR, e->es, e->d, e->s, 32); return 1;
	case MINU: for (x = 0; x < 16u / e->es; x++) {
			uint64_t p = mx_get(&v[e->s], e->es, x), q = mx_get(&v[e->t], e->es, x);
			mx_set(&v[32], e->es, x, p < q ? p : q);
		}
		v[e->d] = v[32]; return 1;
	case LOAD: case LOADX: return !mem_read(u, a, &v[e->d], 16);
	case STORE: case STOREX: return !mem_write(u, a, &v[e->d], 16);
	}
	return 0;
}

/* Unicorn calls the hook for the instruction behind a branch-likely that is not taken as well; the CPU does not run it */
static int skipped(uc *u, uint64_t addr)
{
	uint32_t w, op, k;
	int32_t s, t;

	if (mem_read(u, ph((uint32_t)addr) - 4, &w, 4))
		return 0;
	op = w >> 26; k = w >> 16 & 31; s = (int32_t)g(u, w >> 21 & 31); t = (int32_t)g(u, k);
	switch (op) {
	case 1: return (k & 14) == 2 && (k & 1 ? s < 0 : s >= 0);	/* bltzl, bgezl, bltzall, bgezall */
	case 20: return s != t;		/* beql */
	case 21: return s == t;		/* bnel */
	case 22: return s > 0;		/* blezl */
	case 23: return s <= 0;		/* bgtzl */
	}
	return 0;
}

/* the words themselves are replaced by nop (cam32.py), so the program goes on by itself, in delay slots as well */
void hook(uc *u, uint64_t addr, uint32_t size, struct mod *m)
{
	uint32_t i = (ph((uint32_t)addr) - m->lo) >> 2;

	(void)size;
	if (i < m->n && m->tab[i].kind && !skipped(u, addr) && !run(u, m, m->tab + i)) {
		fprintf(stderr, "mxhook: no model for the MXU2 word at %#x, or its memory access failed\n", (uint32_t)addr);
		emu_stop(u);
	}
}

/* the address of the last instruction (cam32.py, unaligned()) */
void block(uc *u, uint64_t addr, uint32_t size, uint32_t *last) { (void)u; (void)size; *last = (uint32_t)addr; }
