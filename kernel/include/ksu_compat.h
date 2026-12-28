/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __KSU_H_COMPAT
#define __KSU_H_COMPAT

#include <linux/version.h>
#include <linux/task_work.h>

#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 7, 0) && !defined(TWA_RESUME)
#define TWA_RESUME 1
#endif

#endif
