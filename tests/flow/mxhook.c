/* mxhook.c: the MXU2 instructions of a T32 / T33 module in the emulator, as a hook in C.  A T32 frame has 270000 of them, 13 s
 * with the hook of tools/ko_emu/mxu2_uc.py.  That file still decodes the words (cam32.py, class Fast) and tests/t32_oracle/mxu2/t32_mxu2.h
 * holds what each one does; here is only the loop between them and Unicorn. */
#include <stdio.h>
#include "../t32_oracle/mxu2/t32_mxu2.h"
struct ent { int32_t kind, op, es, d, s, t, r, imm; };	/* one per code word; kind: enum below, 0 = not ours */
enum { NONE, OP3, SHI, AND, OR, BSEL, SHUF, Z, MF, MT, REPI, INSF, LI, LOAD, STORE, LOADX, STOREX, BRANCH, SRLRI, MINU, BAD };
typedef void uc;
int (*reg_read)(uc *, int, void *), (*reg_write)(uc *, int, const void *), (*mem_read)(uc *, uint64_t, void *, uint64_t),
	(*mem_write)(uc *, uint64_t, const void *, uint64_t), (*emu_stop)(uc *);
int R0, RPC;			/* Unicorn's numbers of $0 and the program counter */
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

void hook(uc *u, uint64_t addr, uint32_t size, struct mod *m)
{
	uint32_t pc = (uint32_t)addr, i;

	(void)size;
	for (;;) {
		const struct ent *e;

		i = (ph(pc) - m->lo) >> 2;
		if (ph(pc) < m->lo || i >= m->n || !(e = m->tab + i)->kind)
			break;
		if (e->kind == BRANCH) {	/* the word behind a branch is ours, so the branch is evaluated here as well */
			int32_t s = (int32_t)g(u, e->s), t = (int32_t)g(u, e->t);
			int take = e->op == 0 ? s == t : e->op == 1 ? s != t : e->op == 2 ? s <= 0 : e->op == 3 ? s > 0 : e->op == 4 ? s < 0 : s >= 0;

			if ((take || !e->r) && !run(u, m, e + 1))
				goto bad;
			pc += take ? 4 + (uint32_t)e->imm : 8;
		} else if (e->kind == BAD || !run(u, m, e))
			goto bad;
		else
			pc += 4;
	}
	if (pc != (uint32_t)addr)
		reg_write(u, RPC, &pc);
	return;
bad:
	fprintf(stderr, "mxhook: no model for the MXU2 word at %#x, or its memory access failed\n", pc);
	reg_write(u, RPC, &pc);
	emu_stop(u);
}
