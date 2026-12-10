// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include "../../common/test.h"

#include <limits.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

FN_TEST(clock_nanosleep_rejects_unsupported_fixed_clock)
{
	struct timespec req = { 0 };
	const clockid_t invalid_clock_id = INT_MAX;
	// Linux encodes the calling process's CPU scheduling clock as -6.
	const clockid_t process_cpu_clock_id = -6;

	TEST_ERRNO(syscall(SYS_clock_nanosleep, CLOCK_MONOTONIC_RAW, 0, NULL,
			   NULL),
		   EOPNOTSUPP);
	TEST_ERRNO(syscall(SYS_clock_nanosleep, CLOCK_MONOTONIC, 0, NULL, NULL),
		   EFAULT);
	TEST_ERRNO(syscall(SYS_clock_nanosleep, process_cpu_clock_id, 0, NULL,
			   NULL),
		   EFAULT);
	TEST_ERRNO(syscall(SYS_clock_nanosleep, invalid_clock_id, 0, &req,
			   NULL),
		   EINVAL);
}
END_TEST()

FN_TEST(clock_nanosleep_unknown_flag_bit)
{
	struct timespec req = { .tv_sec = 0, .tv_nsec = 0 };

	// The flag (`0xdeadbeef`) is neither 0 nor `TIMER_ABSTIME`.
	// Linux will ignore unknown flag bits.
	TEST_SUCC(syscall(SYS_clock_nanosleep, CLOCK_MONOTONIC, 0xdeadbeef,
			  &req, NULL));
}
END_TEST()
