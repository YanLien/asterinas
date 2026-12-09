// SPDX-License-Identifier: MPL-2.0

#include <sys/sysinfo.h>
#include <unistd.h>

#include "../../common/test.h"

static void *wait_for_sample(void *arg)
{
	pthread_barrier_t *barrier = arg;
	CHECK_WITH(pthread_barrier_wait(barrier),
		   _ret == 0 || _ret == PTHREAD_BARRIER_SERIAL_THREAD);
	return NULL;
}

FN_TEST(sysinfo_counts_threads)
{
	enum { thread_count = 32 };
	pthread_t threads[thread_count];
	pthread_barrier_t barrier;
	struct sysinfo before, running, after;
	CHECK_WITH(pthread_barrier_init(&barrier, NULL, thread_count + 1),
		   _ret == 0);
	CHECK(sysinfo(&before));
	for (int i = 0; i < thread_count; ++i)
		CHECK_WITH(pthread_create(&threads[i], NULL, wait_for_sample,
					  &barrier),
			   _ret == 0);
	CHECK(sysinfo(&running));
	CHECK_WITH(pthread_barrier_wait(&barrier),
		   _ret == 0 || _ret == PTHREAD_BARRIER_SERIAL_THREAD);
	for (int i = 0; i < thread_count; ++i)
		CHECK_WITH(pthread_join(threads[i], NULL), _ret == 0);
	CHECK_WITH(pthread_barrier_destroy(&barrier), _ret == 0);

	// Joining can finish before the kernel removes the exiting threads.
	for (int attempt = 0; attempt < 100; ++attempt) {
		CHECK(sysinfo(&after));
		if (after.procs < running.procs)
			break;
		usleep(1000);
	}

	// Other processes may change the system-wide count between samples.
	TEST_RES(running.procs, _ret > before.procs && _ret > after.procs);
}
END_TEST()
