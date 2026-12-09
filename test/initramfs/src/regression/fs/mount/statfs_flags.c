// SPDX-License-Identifier: MPL-2.0

#include <fcntl.h>
#include <sys/statfs.h>
#include <unistd.h>

#include "../../common/test.h"

// Linux exposes ST_VALID in statfs f_flags, but libc does not define it.
// Reference: <https://codebrowser.dev/linux/linux/include/linux/statfs.h.html#36>.
static const unsigned long st_valid = 0x20;

FN_TEST(statfs_marks_flags_valid)
{
	struct statfs info = { 0 };
	TEST_SUCC(statfs("/", &info));
	TEST_RES(info.f_flags, _ret & st_valid);
}
END_TEST()

FN_TEST(fstatfs_marks_flags_valid)
{
	int fd = CHECK(open("/", O_RDONLY | O_DIRECTORY));
	struct statfs info = { 0 };
	TEST_SUCC(fstatfs(fd, &info));
	TEST_RES(info.f_flags, _ret & st_valid);
	TEST_SUCC(close(fd));
}
END_TEST()
