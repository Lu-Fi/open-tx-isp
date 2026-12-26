/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_tisp_node_2196.sh (openimp #2196): the real /dev/tisp create / destroy bodies on a small chrdev + class model. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
typedef uint32_t dev_t32;
#define dev_t dev_t32
#define T40_DEVNO_MAJOR_SHIFT 20
#define IS_ERR(p) ((uintptr_t)(p) >= (uintptr_t)-4095)
struct class { int live; };
static struct class the_class;
static int region, added, node, __this_module, tisp_cdev, tisp_fops, tispPollValue, dumpQueue, fail;
static uint32_t major;
static struct class *cls;
static int alloc_chrdev_region(dev_t *d, int first, int n, const char *name) { (void)first; (void)n; (void)name; *d = 245U << 20; region = 245; return 0; }
static int register_chrdev_region(dev_t d, int n, const char *name) { (void)n; (void)name; region = (int)(d >> 20); return 0; }
static void unregister_chrdev_region(dev_t d, int n) { (void)n; if ((int)(d >> 20) == region) region = 0; }
#define cdev_init(c, f) ((void)(c), (void)(f))
static int cdev_add(int *c, dev_t d, int n) { (void)c; (void)n; added = (int)(d >> 20); return 0; }
#define cdev_del(c) (added = 0)
static struct class *__class_create(void *m, const char *n, void *k)
{
	(void)m; (void)n; (void)k;
	if (the_class.live || fail)
		return (struct class *)(uintptr_t)-EEXIST;
	the_class.live = 1;
	return &the_class;
}
static void class_destroy(struct class *c) { c->live = 0; }
static void *device_create(struct class *c, void *p, dev_t d, void *v, const char *n) { (void)p; (void)v; (void)n; if (c == &the_class) node = (int)(d >> 20); return c; }
static void device_destroy(struct class *c, dev_t d) { if (c == &the_class && node == (int)(d >> 20)) node = 0; }
#define __init_waitqueue_head(q, n, k) ((void)(q))
#include BODY_INC
#define T(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)
int main(void)
{
	int i;

	for (i = 0; i < 3; i++) {	/* sessions / module reloads */
		T(!tisp_code_create_tuning_node() && region == 245 && added == 245 && node == 245 && the_class.live);
		T(!tisp_code_destroy_tuning_node() && !region && !added && !node && !the_class.live && !major);
	}
	major = 245;			/* second create without a destroy */
	T(!tisp_code_create_tuning_node() && region == 245 && added == 245 && node == 245);
	T(!tisp_code_destroy_tuning_node() && !node && !the_class.live);
	fail = 1;
	T(!tisp_code_create_tuning_node() && !node && !cls);
	T(!tisp_code_destroy_tuning_node());
	return 0;
}
