// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include <fcntl.h>
#include <linux/stat.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "../../common/test.h"

static int fd;

FN_SETUP(open_file)
{
	fd = CHECK(open("/etc/passwd", O_PATH));
}
END_SETUP()

FN_TEST(statx_null_path_fd)
{
	struct statx empty = { 0 };
	struct statx null = { 0 };

	CHECK(syscall(SYS_statx, fd, "", AT_EMPTY_PATH, STATX_BASIC_STATS,
		      &empty));
	TEST_ERRNO(syscall(SYS_statx, fd, NULL, 0, STATX_BASIC_STATS, &null),
		   EFAULT);
#ifndef __asterinas__
	struct statx probe;
	// Linux versions before 6.11 require an empty string.
	SKIP_TEST_IF(syscall(SYS_statx, fd, NULL, AT_EMPTY_PATH,
			     STATX_BASIC_STATS, &probe) < 0 &&
		     errno == EFAULT);
#endif
	TEST_RES(syscall(SYS_statx, fd, NULL, AT_EMPTY_PATH, STATX_BASIC_STATS,
			 &null),
		 _ret == 0 && null.stx_ino == empty.stx_ino &&
			 null.stx_mode == empty.stx_mode &&
			 null.stx_size == empty.stx_size);
}
END_TEST()

FN_TEST(statx_null_path_cwd)
{
	struct statx empty = { 0 };
	struct statx null = { 0 };

#ifndef __asterinas__
	struct statx probe;
	// Some Linux versions only support NULL with nonnegative descriptors.
	SKIP_TEST_IF(syscall(SYS_statx, AT_FDCWD, NULL, AT_EMPTY_PATH,
			     STATX_BASIC_STATS, &probe) < 0 &&
		     errno == EFAULT);
#endif
	CHECK(syscall(SYS_statx, AT_FDCWD, ".", 0, STATX_BASIC_STATS, &empty));
	TEST_RES(syscall(SYS_statx, AT_FDCWD, NULL, AT_EMPTY_PATH,
			 STATX_BASIC_STATS, &null),
		 _ret == 0 && null.stx_ino == empty.stx_ino &&
			 null.stx_mode == empty.stx_mode);
	TEST_ERRNO(syscall(SYS_statx, -1, NULL, AT_EMPTY_PATH,
			   STATX_BASIC_STATS, &null),
		   EBADF);
}
END_TEST()

FN_SETUP(close_file)
{
	CHECK(close(fd));
}
END_SETUP()
