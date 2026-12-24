/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T31 sensor latch slots (openimp #2002).
 *
 * Stock tx-isp-t31.ko (md5 86b9235f) keeps seven {flag, value} pairs at
 * ispcore +0x180 (8 bytes each).  The sensor_set_* callbacks only latch
 * (0xcb0c-0xcc34, a value equal to the sensor attribute is dropped); the
 * frame-start work (ispcore_irq_fs_work 0x66608, sensor expo_fs == 1) or the
 * IRQ thread (ispcore_irq_thread_handle 0x66b30, expo_fs == 0) sends every
 * latched slot in slot order and clears its flag.  Events: jump tables
 * .rodata 0x3b80 (fs work, slot 0..6) and 0x3b9c (thread, slot 1..6).
 * Slot 5 (+0x1a8, VFLIP 0x2000010) is not sent by the fs work; this driver
 * applies a flip in its own path, so the slot is not latched here.
 * The IRQ thread also sends LOGIC (0x2000015, value 0) on every wake-up
 * (0x66b74-0x66ba0) before the slots.
 *
 * Pure code: no kernel dependency, host-tested by
 * tests/check_t31_sensor_slots_2002.sh.
 */
#ifndef TX_ISP_T31_SENSOR_SLOTS_H
#define TX_ISP_T31_SENSOR_SLOTS_H

enum {
	T31_SLOT_AGAIN,		/* +0x180 */
	T31_SLOT_AGAIN_SHORT,	/* +0x188 */
	T31_SLOT_DGAIN,		/* +0x190 */
	T31_SLOT_IT,		/* +0x198 */
	T31_SLOT_IT_SHORT,	/* +0x1a0 */
	T31_SLOT_VFLIP,		/* +0x1a8 */
	T31_SLOT_EXPO,		/* +0x1b0 */
	T31_SLOT_COUNT
};

#define T31_SENSOR_EVENT_LOGIC 0x2000015u

struct t31_sensor_slot {
	unsigned int flag;
	unsigned int val;
};

struct t31_sensor_evt {
	unsigned int event;
	unsigned int val;
};

static const unsigned int t31_sensor_slot_event[T31_SLOT_COUNT] = {
	[T31_SLOT_AGAIN]	= 0x2000007,
	[T31_SLOT_AGAIN_SHORT]	= 0x2000008,
	[T31_SLOT_DGAIN]	= 0x2000009,
	[T31_SLOT_IT]		= 0x2000005,
	[T31_SLOT_IT_SHORT]	= 0x2000006,
	[T31_SLOT_VFLIP]	= 0x2000010,
	[T31_SLOT_EXPO]		= 0x2000016,
};

/* stock sensor_set_*: latch only a value the sensor attribute does not hold;
 * returns 1 when it latched */
static inline int t31_sensor_slot_latch(struct t31_sensor_slot *slots,
					unsigned int slot,
					unsigned int *attr_word,
					unsigned int val)
{
	if (*attr_word == val)
		return 0;
	*attr_word = val;
	slots[slot].flag = 1;
	slots[slot].val = val;
	return 1;
}

/* stock sender loop: every latched slot in slot order, flag cleared; slot 5
 * is skipped and stays.  Returns the number of events written to out. */
static inline unsigned int t31_sensor_slots_take(struct t31_sensor_slot *slots,
						 struct t31_sensor_evt *out)
{
	unsigned int i, n = 0;

	for (i = 0; i < T31_SLOT_COUNT; i++) {
		if (!slots[i].flag || i == T31_SLOT_VFLIP)
			continue;
		out[n].event = t31_sensor_slot_event[i];
		out[n].val = slots[i].val;
		n++;
		slots[i].flag = 0;
	}
	return n;
}

#endif /* TX_ISP_T31_SENSOR_SLOTS_H */
