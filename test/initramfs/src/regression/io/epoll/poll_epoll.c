// SPDX-License-Identifier: MPL-2.0

#include <poll.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include "../../common/test.h"

FN_TEST(poll_epoll_normal_readiness)
{
	int fd = CHECK(eventfd(0, EFD_NONBLOCK));
	int epfd = CHECK(epoll_create1(0));
	struct epoll_event event = { .events = EPOLLIN };
	CHECK(epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &event));

	struct pollfd pfd = { .fd = epfd, .events = POLLRDNORM };
	TEST_RES(poll(&pfd, 1, 0), _ret == 0 && pfd.revents == 0);

	CHECK(eventfd_write(fd, 1));
	TEST_RES(poll(&pfd, 1, 0), _ret == 1 && pfd.revents == POLLRDNORM);
	pfd.events = POLLIN | POLLRDNORM;
	TEST_RES(poll(&pfd, 1, 0),
		 _ret == 1 && pfd.revents == (POLLIN | POLLRDNORM));

	int outer = CHECK(epoll_create1(0));
	event.events = EPOLLRDNORM;
	CHECK(epoll_ctl(outer, EPOLL_CTL_ADD, epfd, &event));
	TEST_RES(epoll_wait(outer, &event, 1, 0),
		 _ret == 1 && event.events == EPOLLRDNORM);

	CHECK(close(outer));
	CHECK(close(epfd));
	CHECK(close(fd));
}
END_TEST()
