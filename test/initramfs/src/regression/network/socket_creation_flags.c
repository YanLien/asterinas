// SPDX-License-Identifier: MPL-2.0

#include "../common/test.h"
#include <fcntl.h>
#include <stddef.h>
#include <sys/socket.h>
#include <unistd.h>

FN_TEST(socket_creation_flags)
{
	const int unknown_flag = 1 << 30;
	const int type = SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK;
	int pair[2];

	int fd = TEST_ERRNO(socket(AF_UNIX, type | unknown_flag, 0), EINVAL);
	if (fd >= 0)
		CHECK(close(fd));
	if (TEST_ERRNO(socketpair(AF_UNIX, type | unknown_flag, 0, pair),
		       EINVAL) == 0) {
		CHECK(close(pair[0]));
		CHECK(close(pair[1]));
	}

	fd = CHECK(socket(AF_UNIX, type, 0));
	TEST_RES(fcntl(fd, F_GETFD), _ret == FD_CLOEXEC);
	TEST_RES(fcntl(fd, F_GETFL), (_ret & O_NONBLOCK) != 0);
	TEST_SUCC(close(fd));

	CHECK(socketpair(AF_UNIX, type, 0, pair));
	for (size_t i = 0; i < 2; i++) {
		TEST_RES(fcntl(pair[i], F_GETFD), _ret == FD_CLOEXEC);
		TEST_RES(fcntl(pair[i], F_GETFL), (_ret & O_NONBLOCK) != 0);
		TEST_SUCC(close(pair[i]));
	}
}
END_TEST()
