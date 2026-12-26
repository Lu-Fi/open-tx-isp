/* openimp #1957: real text (FN_FILE) of T10/T20 firmware branches the scenario replay never takes. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

struct t20_fsm_hdr { void *isp; int32_t state; };
struct t20_fsm_sensor { struct t20_fsm_hdr hdr; int32_t calibrate_countdown; uint8_t field_d8; };
static struct t20_fsm_hdr *t20_hdr(void *p) { return p; }
static uint16_t sensor_calibration_date = 0x1234;
static uint8_t sensor_no = 0x56;
static uint32_t reg[0x800];
static int writes, seq_writes, seq_reg, seq_len, switches, vars;
static uint8_t seq_data[32];
static uint32_t APICAL_READ_32(uint32_t a) { return reg[a / 4]; }
static uint32_t APICAL_WRITE_32(uint32_t a, uint32_t v) { writes++; reg[a / 4] = v; return v; }
#define t20fw_trace(...) ((void)0)
#define usleep_range(a, b) ((void)0)
static uint32_t apical_sbus_read_u32(void *d, uint32_t r) { return 0xa5a5a5a5; }
static uint32_t apical_sbus_read_u16(void *d, uint32_t r) { return 0xa5a5; }
static uint32_t apical_sbus_read_u8(void *d, uint32_t r) { return 0xa5; }
static void sensor_write_data(void *d, uint32_t r, char *b, uint32_t n) { seq_writes++; seq_reg = r; seq_len = n; memcpy(seq_data, b, n); }
static void sensor_load_vars(void) { vars++; }
static uint32_t sensor_fsm_switch_state(int32_t *f, int32_t s) { switches++; ((struct t20_fsm_sensor *)f)->hdr.state = s; return 0; }
char *sensor_load_binary_sequence(int32_t *dev, void *base, int32_t idx);
uint32_t sensor_fsm_process_state(int32_t *f);

#include FN_FILE

static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); bad = 1; } } while (0)

static void wr(int size, uint32_t addr, uint32_t val, int want_writes, uint32_t want)
{
	reg[0x100 / 4] = 0x11223344; writes = 0;
	isp_io_write_sample(0, addr, val, size);
	CHECK(writes == want_writes && reg[0x100 / 4] == want, "write size %d at 0x%x: %d writes, 0x%08x", size, addr, writes, reg[0x100 / 4]);
}

int main(void)
{
	/* index word, then: 0x34 (5 bytes masked, reg 0x10), 0x33 (4 bytes masked, reg 0x20), end */
	uint8_t seq[] = { 2, 0, 0x34, 0x10, 1, 2, 3, 4, 5, 0xff, 0xff, 0xff, 0xff, 0xff,
			  0x33, 0x20, 0x11, 0x22, 0x33, 0x44, 0xff, 0, 0xff, 0, 0 };
	uint8_t copy[sizeof(seq)];
	struct t20_fsm_sensor f = { { 0 } };
	uint32_t v;
	char *end;
	int ret;

	alarm(10);
	wr(4, 0x100, 0xdeadbeef, 1, 0xdeadbeef);
	wr(4, 0x102, 0xdeadbeef, 0, 0x11223344);
	wr(4, 0x101, 0xdeadbeef, 0, 0x11223344);
	wr(2, 0x102, 0xbeef, 1, 0xbeef3344);
	wr(2, 0x101, 0xbeef, 0, 0x11223344);
	wr(1, 0x101, 0xef, 1, 0x1122ef44);

	memcpy(copy, seq, sizeof(seq));
	end = sensor_load_binary_sequence(0, seq, 0);
	CHECK(seq_writes == 1 && seq_reg == 0x20 && seq_len == 4 && !memcmp(seq_data, "\x11\xa5\x33\xa5", 4),
	      "masked sequence: %d writes, last reg 0x%x len %d", seq_writes, seq_reg, seq_len);
	CHECK(end == (char *)&seq[sizeof(seq) - 1] && !memcmp(copy, seq, sizeof(seq)), "sequence end or the table changed");

	ret = selftest_calibration_revision(0, 0, 1, (uintptr_t)&v);
	CHECK(ret == 0 && v == ((0x1234 << 8) | (0x56u << 24)), "revision GET %d 0x%x", ret, v);
	ret = selftest_calibration_revision(0, 0, 0, (uintptr_t)&v);
	CHECK(ret == 2 && v == 0, "revision SET %d", ret);

	f.hdr.state = 6; f.field_d8 = 1;
	sensor_fsm_process_state((int32_t *)&f);
	CHECK(f.hdr.state == 6 && switches == 0, "state 6 with the flag set");
	f.field_d8 = 0;
	sensor_fsm_process_state((int32_t *)&f);
	CHECK(f.hdr.state == 1, "state 6 with the flag clear");

	f.hdr.state = 3; f.calibrate_countdown = 2;
	ret = sensor_fsm_process_event((int32_t *)&f, 11);
	CHECK(ret == 1 && f.hdr.state == 3 && f.calibrate_countdown == 1, "event 11 in state 3: ret %d state %d count %d", ret, f.hdr.state, f.calibrate_countdown);
	sensor_fsm_process_event((int32_t *)&f, 11);
	CHECK(f.hdr.state == 1 && f.calibrate_countdown == 0, "countdown end: state %d", f.hdr.state);
	ret = sensor_fsm_process_event((int32_t *)&f, 11);
	CHECK(ret == 1 && vars == 1 && f.hdr.state == 1, "event 11 in state 1");
	f.hdr.state = 2;
	CHECK(sensor_fsm_process_event((int32_t *)&f, 11) == 0 && f.hdr.state == 2, "event 11 in state 2");
	return bad;
}
