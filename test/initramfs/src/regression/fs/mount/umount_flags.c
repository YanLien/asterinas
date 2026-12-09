// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include <sched.h>
#include <sys/mount.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "../../common/test.h"

static const int unknown_flag = 0x10;

FN_TEST(rejects_unknown_flags_before_path_lookup)
{
	TEST_ERRNO(umount2("", unknown_flag), EINVAL);
	TEST_ERRNO(syscall(SYS_umount2, NULL, unknown_flag), EINVAL);
}
END_TEST()

FN_TEST(rejecting_unknown_flags_preserves_mount)
{
	char dir[] = "/tmp/umount-flags-XXXXXX";
	CHECK(unshare(CLONE_NEWNS));
	CHECK(mount(NULL, "/", NULL, MS_PRIVATE | MS_REC, NULL));
	CHECK_WITH(mkdtemp(dir), _ret != NULL);
	CHECK(mount("tmpfs", dir, "tmpfs", 0, NULL));

	TEST_ERRNO(umount2(dir, MNT_DETACH | unknown_flag), EINVAL);
	TEST_SUCC(umount(dir));
	TEST_SUCC(rmdir(dir));
}
END_TEST()
