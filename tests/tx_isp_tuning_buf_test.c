#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../driver/include/tx_isp/tx_isp_tuning_buf.h"

/* Model of tisp_code_tuning_open/_release: global pointer + count, counted allocs/frees. */
static unsigned long par;
static unsigned int refs;
static int allocs, frees;
static void *live;

static void do_open(void)
{
	if (tisp_tuning_buf_open(par, &refs)) {
		live = calloc(1, 20508);
		allocs++;
		par = (unsigned long)live;
	}
}

static void do_release(void)
{
	if (tisp_tuning_buf_release(par, &refs)) {
		void *p = (void *)par;

		par = 0;
		assert(p == live);
		free(p);
		live = NULL;
		frees++;
	}
}

int main(void)
{
	int i;

	/* two openers, close both: one buffer, one free, no UAF in between */
	do_open(); do_open();
	assert(allocs == 1 && par);
	do_release();
	assert(frees == 0 && par);	/* second opener still has its buffer */
	do_release();
	assert(frees == 1 && par == 0 && refs == 0);
	/* extra close (vendor T41: double free) is a no-op */
	do_release();
	assert(frees == 1);
	/* open-close-open */
	do_open(); do_release(); do_open();
	assert(allocs == 3 && frees == 2 && par);
	do_release();
	assert(frees == 3 && par == 0);
	/* 50 rounds, interleaved A/B */
	for (i = 0; i < 50; i++) {
		do_open(); do_open(); do_release(); do_release();
	}
	assert(allocs == frees && par == 0 && refs == 0);
	puts("tx_isp_tuning_buf_test: ok");
	return 0;
}
