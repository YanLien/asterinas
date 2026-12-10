// SPDX-License-Identifier: MPL-2.0

use core::{cmp, sync::atomic::Ordering};

use ostd::{
    cpu::{self, CpuId, CpuSet},
    mm::VmIo,
    util::id_set::Id,
};

use super::SyscallReturn;
use crate::{
    prelude::*,
    process::{credentials::capabilities::CapSet, pid_table, posix_thread::AsPosixThread},
    security::lsm::hooks as lsm_hooks,
    thread::Tid,
};

pub(super) fn sys_sched_getaffinity(
    tid: Tid,
    cpuset_size_bytes: u32,
    cpu_set_ptr: Vaddr,
    ctx: &Context,
) -> Result<SyscallReturn> {
    // Linux checks the mask length before looking up the thread.
    // See <https://codebrowser.dev/linux/linux/kernel/sched/syscalls.c.html#1271>.
    // The byte-to-bit conversion wraps at the width of Linux's unsigned int argument.
    let cpuset_size_bits = cpuset_size_bytes.wrapping_mul(u8::BITS) as usize;
    if cpuset_size_bits < cpu::num_cpus()
        || !(cpuset_size_bytes as usize).is_multiple_of(SIZE_OF_PART)
    {
        return Err(errno!(EINVAL, "invalid cpuset size"));
    }

    let cpu_set = match tid {
        0 => ctx.thread.atomic_cpu_affinity().load(Ordering::Relaxed),
        _ => match pid_table::pid_table_mut().get_thread(tid) {
            Some(thread) => thread.atomic_cpu_affinity().load(Ordering::Relaxed),
            None => return Err(errno!(ESRCH, "the target thread does not exist")),
        },
    };

    let bytes_written = write_cpu_set_to(ctx.user_space(), &cpu_set, cpu_set_ptr)?;

    Ok(SyscallReturn::Return(bytes_written as isize))
}

// TODO: The manual page of `sched_setaffinity` says that if the thread is not
// running on the CPU specified in the affinity mask, it would be migrated to
// one of the CPUs specified in the mask. We currently do not support this
// feature as the scheduler is not ready for migration yet.
pub(super) fn sys_sched_setaffinity(
    tid: Tid,
    cpuset_size: usize,
    cpu_set_ptr: Vaddr,
    ctx: &Context,
) -> Result<SyscallReturn> {
    let user_cpu_set = read_cpu_set_from(ctx.user_space(), cpuset_size, cpu_set_ptr)?;

    match tid {
        0 => ctx
            .thread
            .atomic_cpu_affinity()
            .store(&user_cpu_set, Ordering::Relaxed),
        _ => {
            let thread = pid_table::pid_table_mut()
                .get_thread(tid)
                .ok_or_else(|| errno!(ESRCH, "the target thread does not exist"))?;
            let posix_thread = thread.as_posix_thread().unwrap();

            let caller_uid = ctx.posix_thread.credentials().euid();
            let target_credentials = posix_thread.credentials();

            if caller_uid != target_credentials.ruid() && caller_uid != target_credentials.euid() {
                let target_process = posix_thread.process();

                lsm_hooks::on_capable(lsm_hooks::CapableContext::new(
                    target_process.user_ns().lock().as_ref(),
                    ctx.posix_thread,
                    CapSet::SYS_NICE,
                ))?;
            }

            thread
                .atomic_cpu_affinity()
                .store(&user_cpu_set, Ordering::Relaxed);
        }
    }

    Ok(SyscallReturn::Return(0))
}

// Linux uses `DECLARE_BITMAP` for `cpu_set_t`, inside which each part is a
// `long`. We use the same scheme to ensure byte endianness compatibility.
type Part = u64;
const SIZE_OF_PART: usize = size_of::<Part>();
const CPUS_IN_PART: usize = SIZE_OF_PART * 8;

fn read_cpu_set_from(
    user_space: CurrentUserSpace,
    cpuset_size: usize,
    cpu_set_ptr: Vaddr,
) -> Result<CpuSet> {
    if cpuset_size == 0 {
        return Err(errno!(EINVAL, "invalid cpuset size"));
    }

    let num_cpus = cpu::num_cpus();

    let mut ret_set = CpuSet::new_empty();

    let nr_parts_to_read = cmp::min(cpuset_size / SIZE_OF_PART, num_cpus.div_ceil(CPUS_IN_PART));
    for part_id in 0..nr_parts_to_read {
        let user_part: Part = user_space.read_val(cpu_set_ptr + part_id * SIZE_OF_PART)?;
        for bit_id in 0..CPUS_IN_PART {
            if user_part & (1 << bit_id) != 0 {
                // If the CPU ID is invalid, just ignore it.
                let Ok(cpu_id) = CpuId::try_from(part_id * CPUS_IN_PART + bit_id) else {
                    continue;
                };
                ret_set.add(cpu_id);
            }
        }
    }

    if ret_set.is_empty() {
        return Err(errno!(EINVAL, "empty cpuset"));
    }

    Ok(ret_set)
}

fn write_cpu_set_to(
    user_space: CurrentUserSpace,
    cpu_set: &CpuSet,
    cpu_set_ptr: Vaddr,
) -> Result<usize> {
    let nr_parts = cpu::num_cpus().div_ceil(CPUS_IN_PART);
    let mut user_part: Part = 0;
    let mut part_idx = 0;
    for cpu_id in cpu_set.iter() {
        let id = cpu_id.as_usize();
        while part_idx < id / CPUS_IN_PART {
            user_space.write_val(cpu_set_ptr + part_idx * SIZE_OF_PART, &user_part)?;
            user_part = 0;
            part_idx += 1;
        }
        user_part |= 1 << (id % CPUS_IN_PART);
    }

    while part_idx < nr_parts {
        user_space.write_val(cpu_set_ptr + part_idx * SIZE_OF_PART, &user_part)?;
        user_part = 0;
        part_idx += 1;
    }

    Ok(nr_parts * SIZE_OF_PART)
}
