/* Host run of the T40 pipeline lock (t40_pipe_lock / t40_pipe_unlock, taken from the driver source) with real threads:
 * mutual exclusion, a second lock by the owner, free at the end (openimp #2120). */
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>

struct task_struct { int id; };
static __thread struct task_struct *current;
#define READ_ONCE(x) __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define WRITE_ONCE(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#define mutex_lock pthread_mutex_lock
#define mutex_unlock pthread_mutex_unlock
static pthread_mutex_t t40_pipe_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct task_struct *t40_pipe_owner;
static unsigned int t40_pipe_depth;
#include "lock.inc"

#define THREADS 4
#define ROUNDS 20000
static volatile int refcnt, inside, bad;

static void *run(void *arg)
{
	int i, n;

	current = arg;
	for (i = 0; i < ROUNDS; i++) {
		t40_pipe_lock();
		if (inside++)
			bad++;
		n = refcnt;
		t40_pipe_lock();		/* the replay of a stream start */
		if (!(i & 63))
			sched_yield();
		t40_pipe_unlock();
		refcnt = n + ((i & 1) ? -1 : 1);
		if (--inside)
			bad++;
		t40_pipe_unlock();
	}
	return NULL;
}

int main(void)
{
	static struct task_struct task[THREADS];
	pthread_t t[THREADS];
	int i;

	for (i = 0; i < THREADS; i++)
		if (pthread_create(&t[i], NULL, run, &task[i]))
			return 2;
	for (i = 0; i < THREADS; i++)
		pthread_join(t[i], NULL);
	if (bad || refcnt || t40_pipe_owner || t40_pipe_depth || pthread_mutex_trylock(&t40_pipe_mutex)) {
		printf("pipeline lock: bad=%d refcnt=%d owner=%p depth=%u\n", bad, refcnt, (void *)t40_pipe_owner, t40_pipe_depth);
		return 1;
	}
	printf("pipeline lock: %d threads x %d, count 0, free at the end\n", THREADS, ROUNDS);
	return 0;
}
