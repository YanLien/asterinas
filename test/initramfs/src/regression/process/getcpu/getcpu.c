// SPDX-License-Identifier: MPL-2.0

#include "../../common/test.h"

#include <limits.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

FN_TEST(getcpu)
{
	struct int_pair {
		unsigned int first;
		unsigned int second;
	};

	struct int_pair cpu = { .first = 0xdeadbeef, .second = 0xbeefdead };
	struct int_pair node = { .first = 0xbeefdead, .second = 0xdeadbeef };

	// Use `syscall()` here because `getcpu()` from glibc may not use
	// the system call to retrieve CPU information.
	TEST_SUCC(syscall(SYS_getcpu, NULL, NULL, NULL));

	// Our CI has a maximum of 4 CPUs, and NUMA support is not yet
	// available. Update these conditions if we have more than 4 CPUs
	// or if NUMA support is added.
	TEST_RES(syscall(SYS_getcpu, &cpu, &node, NULL),
		 cpu.first < 4 && cpu.second == 0xbeefdead && node.first == 0 &&
			 node.second == 0xdeadbeef);
}
END_TEST()

FN_TEST(getcpu_writes_each_output_on_fault)
{
	long page_size = CHECK(sysconf(_SC_PAGESIZE));
	void *inaccessible =
		CHECK_WITH(mmap(NULL, page_size, PROT_NONE,
				MAP_PRIVATE | MAP_ANONYMOUS, -1, 0),
			   _ret != MAP_FAILED);
	unsigned int cpu = UINT_MAX;
	unsigned int node = UINT_MAX;

	TEST_ERRNO(syscall(SYS_getcpu, inaccessible, &node, NULL), EFAULT);
	TEST_RES(node, _ret != UINT_MAX);
	TEST_ERRNO(syscall(SYS_getcpu, &cpu, inaccessible, NULL), EFAULT);
	TEST_RES(cpu, _ret != UINT_MAX);

	CHECK(munmap(inaccessible, page_size));
}
END_TEST()
