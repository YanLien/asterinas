// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "../../common/test.h"

FN_TEST(getrusage_requires_output)
{
	const int invalid_selector = 2;
	struct rusage usage;
	TEST_SUCC(getrusage(RUSAGE_SELF, &usage));
	TEST_ERRNO(syscall(SYS_getrusage, RUSAGE_SELF, NULL), EFAULT);
	TEST_ERRNO(syscall(SYS_getrusage, RUSAGE_CHILDREN, NULL), EFAULT);
	TEST_ERRNO(syscall(SYS_getrusage, RUSAGE_THREAD, NULL), EFAULT);
	TEST_ERRNO(syscall(SYS_getrusage, invalid_selector, NULL), EINVAL);
}
END_TEST()
