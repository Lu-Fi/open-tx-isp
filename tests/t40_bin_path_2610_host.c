/* check_t40_bin_path_2610.sh: the T40 default-bin-path set / get ioctls and SwitchBin with hostile paths.  The driver
 * keeps pointers in 32-bit words: objects and stack are mapped below 4 GiB. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#define __user
#define EFAULT 14
#define EINVAL 22
#define KERN_INFO ""
#define T40_CORE_BIN_PATH 0x554
#define REGTRACE_TISP_VIDIOC_SET_DEFAULT_BIN_PATH 0xc004542aU
#define T40_IOC_ERR(...) do { } while (0)
#define printk(...) 0
#define isp_printf(...) 0
#define t40_1138_16 ""
#define t40_1138_17 ""
#define t40_1138_18 ""
#define t40_1146_66 ""
#define t40_1146_67 ""
#define strlcpy kstrlcpy
static size_t strlcpy(char *d, const char *s, size_t n)
{
	size_t l = strlen(s);

	if (n) {
		size_t c = l < n ? l : n - 1;

		memcpy(d, s, c);
		d[c] = 0;
	}
	return l;
}
/* a format that expands goes here instead of over the stack */
static int expanded;
static int fake_sprintf(char *d, const char *f, ...)
{
	if (strchr(f, '%') || strlen(f) > 63) {
		expanded++;
		strcpy(d, "expanded");
		return 0;
	}
	strcpy(d, f);
	return strlen(f);
}
#define sprintf fake_sprintf
static unsigned long copy_from_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static int private_copy_from_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static int private_copy_to_user(unsigned long d, int32_t s, size_t n) { memcpy((void *)d, (void *)(uintptr_t)(uint32_t)s, n); return 0; }
static char regtrace_t40_user_bin_path[64];
static const char *regtrace_t40_resolve_bin_path(void) { return regtrace_t40_user_bin_path; }
static uint8_t *core_obj;
static uintptr_t regtrace_resolve_core_dev(void) { return (uintptr_t)core_obj; }
static bool regtrace_is_kernel_ptr(const void *p) { return p; }
static char opened[128];
static int terminated;
static uint32_t tisp_switch_bin(uint32_t vin, uintptr_t req)
{
	terminated = memchr((char *)req + 4, 0, 64) != NULL;
	snprintf(opened, sizeof(opened), "%.64s", (char *)req + 4);
	return 0;
}
#include "path.inc"

static int bad;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); bad = 1; } } while (0)
static void *cases(void *arg)
{
	static const char *const path[] = { "/x%200d", "/%s%s%s%n", "/etc/sensor/a.bin", "" };
	uint32_t file[0x40] = { 0 }, vin_dev[0x80] = { 0 }, ctx[80] = { 0 }, user[32], k, v, buf[64];

	(void)arg;

	/* file object +0x30 -> VIN subdev +0x10c -> core */
	file[0x30 / 4] = (uint32_t)(uintptr_t)vin_dev;
	vin_dev[0x10c / 4] = (uint32_t)(uintptr_t)core_obj;
	ctx[268 / 4] = (uint32_t)(uintptr_t)core_obj;
	*(uint32_t *)(core_obj + 296) = *(uint32_t *)(core_obj + 300) = 4;
	for (v = 0; v < 2; v++)
		for (k = 0; k < sizeof(path) / sizeof(path[0]); k++) {
			memset(user, 0, 68);
			user[0] = v;
			strcpy((char *)&user[1], path[k]);
			CHECK(!set_ioctl(0xc004542aU, (unsigned long)user), "set");
			memset(user + 1, 'z', 64);
			memset(buf, 0xa5, sizeof(buf));
			CHECK(!get_ioctl(buf, (uint32_t)(uintptr_t)file, (unsigned long)user), "get");
			CHECK(!strcmp((char *)&user[1], path[k]), "GetDefaultBinPath does not give the path back as it was set");
			CHECK(buf[17] == 0xa5a5a5a5U, "get writes past the 68-byte record");
			memset(user, 0, sizeof(user));
			opened[0] = '?';
			CHECK(!tx_isp_switch_bin_isra_22(v, (uintptr_t)ctx, (uint32_t)(uintptr_t)user), "switch");
			CHECK(!strcmp(opened, path[k]) && terminated, "SwitchBin does not open the stored path");
		}
	/* 64 bytes without an end, as the set path and as the SwitchBin name */
	memset(user, 'a', 68);
	user[0] = 0;
	CHECK(!set_ioctl(0xc004542aU, (unsigned long)user), "set");
	CHECK(memchr(core_obj + T40_CORE_BIN_PATH, 0, 64), "the stored path has no end");
	memset(buf, 0xa5, sizeof(buf));
	memset(core_obj + T40_CORE_BIN_PATH, 'b', 68 + 40);	/* a stored path without an end does not leave the record either */
	CHECK(!get_ioctl(buf, (uint32_t)(uintptr_t)file, (unsigned long)user), "get");
	CHECK(buf[17] == 0xa5a5a5a5U, "get writes past the 68-byte record");
	user[0] = 1;
	memset(user + 1, 'a', 64);
	CHECK(!tx_isp_switch_bin_isra_22(0, (uintptr_t)ctx, (uint32_t)(uintptr_t)user), "switch");
	CHECK(terminated, "the SwitchBin name has no end");
	CHECK(!expanded, "a path is used as the sprintf format");
	return NULL;
}

int main(void)
{
	size_t n = 1 << 20;
	uint8_t *low = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	pthread_attr_t a;
	pthread_t t;

	if (low == MAP_FAILED)
		return 2;
	core_obj = low;
	pthread_attr_init(&a);
	if (pthread_attr_setstack(&a, low + n / 2, n / 2) || pthread_create(&t, &a, cases, NULL))
		return 2;
	pthread_join(t, NULL);
	return bad;
}
