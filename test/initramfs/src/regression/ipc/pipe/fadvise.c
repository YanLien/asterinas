// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../common/test.h"

FN_TEST(rejects_anonymous_pipe)
{
	int fds[2];
	CHECK(pipe(fds));

	TEST_RES(posix_fadvise(fds[0], 0, 0, POSIX_FADV_NORMAL),
		 _ret == ESPIPE);
	// The pipe error takes precedence over invalid advice.
	TEST_RES(posix_fadvise(fds[1], 0, 0, -1), _ret == ESPIPE);

	TEST_SUCC(close(fds[0]));
	TEST_SUCC(close(fds[1]));
}
END_TEST()

FN_TEST(rejects_fifo)
{
	char dir[] = "/tmp/fadvise-fifo-XXXXXX";
	CHECK_WITH(mkdtemp(dir), _ret != NULL);
	int dir_fd = CHECK(open(dir, O_RDONLY | O_DIRECTORY));
	CHECK(mkfifoat(dir_fd, "fifo", 0600));

	int fd = CHECK(openat(dir_fd, "fifo", O_RDONLY | O_NONBLOCK));
	TEST_RES(posix_fadvise(fd, 0, 0, POSIX_FADV_NORMAL), _ret == ESPIPE);
	TEST_SUCC(close(fd));

	fd = CHECK(openat(dir_fd, "fifo", O_PATH));
	TEST_RES(posix_fadvise(fd, 0, 0, POSIX_FADV_NORMAL), _ret == EBADF);
	TEST_SUCC(close(fd));

	TEST_SUCC(unlinkat(dir_fd, "fifo", 0));
	TEST_SUCC(close(dir_fd));
	TEST_SUCC(rmdir(dir));
}
END_TEST()
