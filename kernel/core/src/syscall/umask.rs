// SPDX-License-Identifier: MPL-2.0

use super::SyscallReturn;
use crate::{fs::thread_info::FileCreationMask, prelude::*};

pub(super) fn sys_umask(mask: u16, ctx: &Context) -> Result<SyscallReturn> {
    debug!("mask = 0o{:o}", mask);
    let mask = FileCreationMask::from_bits_truncate(mask);
    let old_mask = ctx.thread_local.borrow_fs().swap_umask(mask);
    Ok(SyscallReturn::Return(old_mask.get() as _))
}
