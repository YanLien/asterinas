// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <sys/personality.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include "../../common/test.h"

#define GET_PERSONALITY 0xffffffffUL

static void on_sigalrm(int sig)
{
	(void)sig;
}

FN_TEST(ppoll_clears_expired_timeout)
{
	struct timespec timeout = { .tv_nsec = 10000000 };

	TEST_RES(syscall(SYS_ppoll, NULL, 0, &timeout, NULL, 0),
		 _ret == 0 && timeout.tv_sec == 0 && timeout.tv_nsec == 0);
}
END_TEST()

FN_TEST(ppoll_reports_time_remaining_after_signal)
{
	const time_t timeout_sec = 3;
	struct timespec timeout = { .tv_sec = timeout_sec };
	struct itimerval timer = { .it_value = { .tv_usec = 100000 } };
	sigset_t blocked, old_mask;
	const uint64_t wait_mask = 0;

	CHECK(signal(SIGALRM, on_sigalrm));
	CHECK(sigemptyset(&blocked));
	CHECK(sigaddset(&blocked, SIGALRM));
	CHECK(sigprocmask(SIG_BLOCK, &blocked, &old_mask));
	CHECK(setitimer(ITIMER_REAL, &timer, NULL));
	/* The raw syscall uses a 64-bit mask and unblocks the alarm when polling. */
	TEST_ERRNO(syscall(SYS_ppoll, NULL, 0, &timeout, &wait_mask,
			   sizeof(wait_mask)),
		   EINTR);
	TEST_RES(timeout.tv_sec, _ret >= 1 && _ret < timeout_sec);
	CHECK(sigprocmask(SIG_SETMASK, &old_mask, NULL));
}
END_TEST()

FN_TEST(ppoll_accepts_read_only_timeout)
{
	static const struct timespec timeout = { .tv_nsec = 10000000 };

	TEST_RES(syscall(SYS_ppoll, NULL, 0, &timeout, NULL, 0), _ret == 0);
}
END_TEST()

FN_TEST(ppoll_preserves_sticky_timeout)
{
	const long timeout_ns = 10000000;
	struct timespec timeout = { .tv_nsec = timeout_ns };
	int prior_personality = CHECK(personality(GET_PERSONALITY));
	int result = personality(prior_personality | STICKY_TIMEOUTS);

#ifndef __asterinas__
	SKIP_TEST_IF(result < 0 && errno == EPERM);
#endif
	CHECK(result);
	TEST_RES(syscall(SYS_ppoll, NULL, 0, &timeout, NULL, 0),
		 _ret == 0 && timeout.tv_sec == 0 &&
			 timeout.tv_nsec == timeout_ns);
	CHECK(personality(prior_personality));
}
END_TEST()
