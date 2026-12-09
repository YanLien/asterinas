// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#include "../../common/test.h"

FN_TEST(rejects_negative_length)
{
	int fd = CHECK(memfd_create("fadvise", MFD_CLOEXEC));
	TEST_RES(posix_fadvise(fd, 0, -1, POSIX_FADV_NORMAL), _ret == EINVAL);
	TEST_RES(posix_fadvise(fd, 0, 0, POSIX_FADV_NORMAL), _ret == 0);
	TEST_SUCC(close(fd));
}
END_TEST()
