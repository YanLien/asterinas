// SPDX-License-Identifier: MPL-2.0

#include <stdint.h>
#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>

#include "../../common/test.h"

static int tfd;
static int epfd;
static struct epoll_event ev;

static const struct itimerspec ten_ms = {
	.it_value = { .tv_sec = 0, .tv_nsec = 10 * 1000 * 1000 },
};
static const struct itimerspec disarmed = { 0 };

FN_SETUP(create)
{
	tfd = CHECK(timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK));
	epfd = CHECK(epoll_create1(0));

	struct epoll_event add = { .events = EPOLLIN, .data.fd = tfd };
	CHECK(epoll_ctl(epfd, EPOLL_CTL_ADD, tfd, &add));
}
END_SETUP()

FN_TEST(disarm_clears_readiness)
{
	uint64_t ticks;

	TEST_SUCC(timerfd_settime(tfd, 0, &ten_ms, NULL));
	TEST_RES(epoll_wait(epfd, &ev, 1, 1000), _ret == 1);

	// Disarming resets the expiration count, so the fd is no longer readable.
	TEST_SUCC(timerfd_settime(tfd, 0, &disarmed, NULL));
	TEST_RES(epoll_wait(epfd, &ev, 1, 0), _ret == 0);
	TEST_ERRNO(read(tfd, &ticks, sizeof(ticks)), EAGAIN);
}
END_TEST()

FN_TEST(read_clears_readiness)
{
	uint64_t ticks;

	TEST_SUCC(timerfd_settime(tfd, 0, &ten_ms, NULL));
	TEST_RES(epoll_wait(epfd, &ev, 1, 1000), _ret == 1);

	TEST_RES(read(tfd, &ticks, sizeof(ticks)),
		 _ret == sizeof(ticks) && ticks == 1);
	TEST_RES(epoll_wait(epfd, &ev, 1, 0), _ret == 0);
}
END_TEST()

FN_TEST(rearm_restores_readiness)
{
	uint64_t ticks;

	TEST_SUCC(timerfd_settime(tfd, 0, &ten_ms, NULL));
	TEST_RES(epoll_wait(epfd, &ev, 1, 1000), _ret == 1);

	// Rearming also resets the count; the fd becomes readable again only
	// when the new timeout expires.
	TEST_SUCC(timerfd_settime(tfd, 0, &ten_ms, NULL));
	TEST_RES(epoll_wait(epfd, &ev, 1, 0), _ret == 0);
	TEST_RES(epoll_wait(epfd, &ev, 1, 1000), _ret == 1);
	TEST_RES(read(tfd, &ticks, sizeof(ticks)),
		 _ret == sizeof(ticks) && ticks == 1);
}
END_TEST()

struct timerfd_info {
	unsigned int settime_flags;
	unsigned long long seconds;
	unsigned long long nanoseconds;
};

static struct timerfd_info read_timerfd_info(int fd)
{
	char path[64];
	CHECK_WITH(snprintf(path, sizeof(path), "/proc/self/fdinfo/%d", fd),
		   _ret > 0 && _ret < sizeof(path));
	FILE *file = CHECK_WITH(fopen(path, "r"), _ret != NULL);
	struct timerfd_info info = { 0 };
	int flags_read = 0, value_read = 0;
	char line[128];
	while (fgets(line, sizeof(line), file)) {
		flags_read += sscanf(line, "settime flags: %o",
				     &info.settime_flags) == 1;
		value_read += sscanf(line, "it_value: (%llu, %llu)",
				     &info.seconds, &info.nanoseconds) == 2;
	}
	CHECK_WITH(flags_read, _ret == 1);
	CHECK_WITH(value_read, _ret == 1);
	CHECK(fclose(file));
	return info;
}

FN_TEST(fdinfo_reports_remaining_time_and_flags)
{
	const unsigned int timeout_seconds = 60;
	int fd = CHECK(timerfd_create(CLOCK_REALTIME, 0));
	struct itimerspec deadline = { 0 };
	CHECK(clock_gettime(CLOCK_REALTIME, &deadline.it_value));
	deadline.it_value.tv_sec += timeout_seconds;
	TEST_SUCC(timerfd_settime(fd, TFD_TIMER_ABSTIME, &deadline, NULL));

	struct timerfd_info info = read_timerfd_info(fd);
	TEST_RES(info.seconds, _ret > 0 && _ret <= timeout_seconds);
	TEST_RES(info.nanoseconds, _ret < 1000000000);
	TEST_RES(info.settime_flags, _ret == TFD_TIMER_ABSTIME);

	TEST_SUCC(timerfd_settime(fd, 0, &disarmed, NULL));
	info = read_timerfd_info(fd);
	TEST_RES(info.seconds, _ret == 0 && info.nanoseconds == 0);
	TEST_RES(info.settime_flags, _ret == 0);
	TEST_SUCC(close(fd));
}
END_TEST()

FN_TEST(cleanup)
{
	TEST_SUCC(close(epfd));
	TEST_SUCC(close(tfd));
}
END_TEST()
