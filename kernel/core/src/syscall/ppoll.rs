// SPDX-License-Identifier: MPL-2.0

use core::time::Duration;

use ostd::mm::VmIo;

use super::{
    SyscallReturn,
    poll::do_sys_poll,
    rt_sigprocmask::{RequireFullSize, UserSigSetPtr},
};
use crate::{
    prelude::*,
    process::posix_thread::{ContextPthreadAdminApi, Personality},
    time::{clocks::MonotonicClock, timer::Timeout, timespec_t, wait::ManagedTimeout},
};

pub(super) fn sys_ppoll(
    fds: Vaddr,
    nfds: u32,
    timespec_addr: Vaddr,
    sigmask_addr: Vaddr,
    sigmask_size: usize,
    ctx: &Context,
) -> Result<SyscallReturn> {
    let user_space = ctx.user_space();

    let (timeout, duration) = if timespec_addr != 0 {
        let time_spec = user_space.read_val::<timespec_t>(timespec_addr)?;
        let duration = Duration::try_from(time_spec)?;
        let mut timeout = ManagedTimeout::new_with_manager(
            Timeout::After(duration),
            MonotonicClock::timer_manager(),
        );
        // Freeze before cloning so the wait and write-back share one deadline.
        timeout.freeze();
        (Some(timeout), duration)
    } else {
        (None, Duration::ZERO)
    };

    if sigmask_addr != 0 {
        let sigmask_ptr = {
            let size_policy = RequireFullSize::new(sigmask_size)?;
            UserSigSetPtr::new(&user_space, sigmask_addr, size_policy)
        };
        let sigmask = sigmask_ptr.read_val()?;
        ctx.save_and_set_sig_mask(sigmask);
    }

    let result = do_sys_poll(fds, nfds, timeout.clone(), ctx);

    if let Some(timeout) = timeout
        && !duration.is_zero()
        && !Personality::from_bits_truncate(ctx.posix_thread.personality())
            .contains(Personality::STICKY_TIMEOUTS)
    {
        // Keep the remaining time representable even if the clock steps backwards.
        let remaining = timespec_t::from(timeout.remain().min(duration));
        // Linux preserves the poll result if the timeout was readable but cannot be written.
        let _ = user_space.write_val(timespec_addr, &remaining);
    }

    result
}
