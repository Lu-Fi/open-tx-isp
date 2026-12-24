/* openimp #1960 (A-11): T10/T20 MMAP pool put (frame_channel_vb2_put, real text in FN_FILE) against the
 * behaviour its comment states: the cursor retreats by the freed top-most buffer only, holes below a live
 * buffer are not reused, the pool resets when it is empty.  alloc() mirrors frame_channel_vb2_alloc's
 * accounting (used += PAGE_ALIGN(size), live++). */
#include <stdio.h>
#include <stdlib.h>
#define PAGE_SIZE 4096u
#define PAGE_ALIGN(x) (((x) + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1))
typedef struct { int v; } atomic_t;
static int atomic_dec_and_test(atomic_t *a) { return --a->v == 0; }
struct mutex { int held; };
#define mutex_lock(m) ((m)->held++)
#define mutex_unlock(m) ((m)->held--)
struct vb2_mmap_conf { unsigned int paddr, size, used; };
struct vb2_dc_conf { struct vb2_mmap_conf mmap; struct mutex mlock; };
struct vb2_dc_buf { struct vb2_dc_conf *conf; unsigned int paddr, size; atomic_t refcount; };
#define kfree free
#include FN_FILE

static struct vb2_dc_conf conf = { { 0x2000000u, 4 * PAGE_SIZE, 0 }, { 0 } };
static struct vb2_dc_buf *alloc(unsigned int size)
{
	struct vb2_dc_buf *b;

	if (PAGE_ALIGN(size) > conf.mmap.size - conf.mmap.used)
		return NULL;
	b = calloc(1, sizeof(*b));
	b->conf = &conf; b->size = size; b->paddr = conf.mmap.paddr + conf.mmap.used; b->refcount.v = 1;
	conf.mmap.used += PAGE_ALIGN(size);
	t20_mmap_live++;
	return b;
}

int main(void)
{
	struct vb2_dc_buf *a, *b, *c, *d;
	int bad = 0;

	a = alloc(PAGE_SIZE); b = alloc(PAGE_SIZE); c = alloc(100);
	frame_channel_vb2_put(a);			/* hole at the bottom */
	if (conf.mmap.used != 3 * PAGE_SIZE) { printf("FAIL: freeing a lower buffer moved the cursor to %u\n", conf.mmap.used); bad = 1; }
	frame_channel_vb2_put(c);			/* top-most: cursor retreats by its size only */
	if (conf.mmap.used != 2 * PAGE_SIZE) { printf("FAIL: top-most free: used %u\n", conf.mmap.used); bad = 1; }
	d = alloc(3 * PAGE_SIZE);			/* room in hole + top, but holes are not reused */
	if (d) { printf("FAIL: hole was reused (comment says it is not)\n"); bad = 1; }
	frame_channel_vb2_put(b);			/* pool empty: reset */
	if (conf.mmap.used != 0 || t20_mmap_live) { printf("FAIL: empty pool used %u live %u\n", conf.mmap.used, t20_mmap_live); bad = 1; }
	d = alloc(4 * PAGE_SIZE);
	if (!d || d->paddr != conf.mmap.paddr) { printf("FAIL: full-pool alloc after the reset\n"); bad = 1; }
	if (conf.mlock.held) { printf("FAIL: mlock held\n"); bad = 1; }
	if (!bad) printf("t20_mmap_pool_1960: ok\n");
	return bad;
}
