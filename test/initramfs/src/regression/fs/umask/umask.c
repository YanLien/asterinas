// SPDX-License-Identifier: MPL-2.0

#include <sys/stat.h>

#include "../../common/test.h"

FN_TEST(ignore_non_permission_bits)
{
	mode_t old_mask = CHECK_WITH(umask(0022), _ret <= 0777);

	TEST_RES(umask(S_IFREG | S_ISUID | 0077), _ret == 0022);
	TEST_RES(umask((mode_t)-1), _ret == 0077);
	TEST_RES(umask(old_mask), _ret == 0777);
}
END_TEST()
