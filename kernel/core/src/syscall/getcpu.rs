// SPDX-License-Identifier: MPL-2.0

use ostd::{cpu::CpuId, mm::VmIo};

use super::SyscallReturn;
use crate::prelude::*;

pub(super) fn sys_getcpu(
    cpu: Vaddr,
    node: Vaddr,
    _tcache: Vaddr,
    ctx: &Context,
) -> Result<SyscallReturn> {
    // The third argument `tcache` is unused since Linux 2.6.24, so we ignore it.

    // The system call itself is inherently racy, so using `current_racy` here should be fine.
    let current_cpu: u32 = CpuId::current_racy().into();
    // TODO: Support NUMA.
    let current_node = 0u32;

    debug!(
        "[sys_getcpu]: cpu = {} (total {}), node = {}",
        current_cpu,
        ostd::cpu::num_cpus(),
        current_node,
    );

    // Linux attempts both requested writes even if the first fails.
    // See <https://codebrowser.dev/linux/linux/kernel/sys.c.html#2879>.
    let user_space = ctx.user_space();
    let cpu_failed = cpu != 0 && user_space.write_val(cpu, &current_cpu).is_err();
    let node_failed = node != 0 && user_space.write_val(node, &current_node).is_err();
    if cpu_failed || node_failed {
        return Err(errno!(EFAULT));
    }

    Ok(SyscallReturn::Return(0))
}
