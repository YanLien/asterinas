// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include "../../common/test.h"

#include <limits.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

FN_TEST(getaffinity_mask_size)
{
	const unsigned int wrapping_size = UINT_MAX / CHAR_BIT + 1;
	size_t mask_size = sizeof(cpu_set_t);
	cpu_set_t *mask = NULL;

	// A Linux host can have more CPU IDs than fit in cpu_set_t.
	for (;;) {
		mask = CHECK_WITH(realloc(mask, mask_size), _ret != NULL);
		long result =
			syscall(SYS_sched_getaffinity, 0, mask_size, mask);
		if (result >= 0)
			break;
		int error = errno;
		CHECK_WITH(error, _ret == EINVAL);
		CHECK_WITH(mask_size, _ret < wrapping_size / 2);
		mask_size *= 2;
	}

	TEST_ERRNO(syscall(SYS_sched_getaffinity, 0, 0, mask), EINVAL);
	TEST_ERRNO(syscall(SYS_sched_getaffinity, 0, sizeof(unsigned long) - 1,
			   mask),
		   EINVAL);
	TEST_ERRNO(syscall(SYS_sched_getaffinity, 0, mask_size - 1, mask),
		   EINVAL);
	TEST_ERRNO(syscall(SYS_sched_getaffinity, 0, wrapping_size, mask),
		   EINVAL);
	TEST_ERRNO(syscall(SYS_sched_getaffinity, -1, 0, mask), EINVAL);
	TEST_ERRNO(syscall(SYS_sched_getaffinity, -1, mask_size + 1, mask),
		   EINVAL);
	TEST_ERRNO(syscall(SYS_sched_getaffinity, -1, mask_size, mask), ESRCH);
	TEST_ERRNO(syscall(SYS_sched_getaffinity, -1, wrapping_size + mask_size,
			   mask),
		   ESRCH);

	memset(mask, 0, mask_size);
	long nr_cpus = CHECK(sysconf(_SC_NPROCESSORS_CONF));
#ifdef __asterinas__
	const long word_bytes = sizeof(unsigned long);
	const long bits_per_word = CHAR_BIT * word_bytes;
	const long mask_bytes =
		(nr_cpus + bits_per_word - 1) / bits_per_word * word_bytes;
	long copied = TEST_RES(
		syscall(SYS_sched_getaffinity, 0, mask_bytes, mask),
		_ret == mask_bytes && CPU_COUNT_S(mask_size, mask) > 0);

	// Distinct initial values reveal any bytes that the kernel did not copy.
	cpu_set_t *copy = CHECK_WITH(malloc(mask_size), _ret != NULL);
	memset(copy, UCHAR_MAX, mask_size);
	TEST_RES(syscall(SYS_sched_getaffinity, 0, mask_size, copy),
		 _ret == copied && _ret > 0 && (size_t)_ret <= mask_size &&
			 memcmp(mask, copy, _ret) == 0);
	if (copied > 0 && (size_t)copied <= mask_size) {
		unsigned char *bytes = (unsigned char *)copy;
		size_t end = copied;

		while (end < mask_size && bytes[end] == UCHAR_MAX)
			end++;
		TEST_RES(end, _ret == mask_size);
	}
	free(copy);
#else
	TEST_RES(syscall(SYS_sched_getaffinity, 0, mask_size, mask),
		 _ret >= (long)sizeof(unsigned long) &&
			 _ret % sizeof(unsigned long) == 0 &&
			 _ret <= (long)mask_size &&
			 CPU_COUNT_S(mask_size, mask) > 0);
#endif

	if (nr_cpus > (long)(CHAR_BIT * sizeof(unsigned long)))
		TEST_ERRNO(syscall(SYS_sched_getaffinity, 0,
				   sizeof(unsigned long), mask),
			   EINVAL);
	free(mask);
}
END_TEST()
