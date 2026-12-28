/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __KSU_H_PAUSE_MACHINE
#define __KSU_H_PAUSE_MACHINE

#include <linux/atomic.h>
#include <linux/cpu.h>
#include <linux/hardirq.h>
#include <linux/kernel.h>
#include <linux/preempt.h>
#include <linux/smp.h>

/*
 * Run master_fn with all other CPUs held in an IPI spin loop. Unlike
 * stop_machine(), the master CPU remains preemptible and can allocate memory,
 * which is required when modifying the legacy SELinux policydb in place.
 */
#define KSU_PAUSE_SYNC_SPIN 0
#define KSU_PAUSE_SYNC_FREE 1

struct ksu_pause_machine_ctx {
    atomic_t entered;
    int release;
    atomic_t remaining;
};

static void ksu_pause_machine_slave(void *data)
{
    struct ksu_pause_machine_ctx *ctx = data;

    WARN_ON_ONCE(!irqs_disabled());
    WARN_ON_ONCE(preemptible());

    atomic_inc(&ctx->entered);
    smp_mb();
    while (smp_load_acquire(&ctx->release) == KSU_PAUSE_SYNC_SPIN)
        cpu_relax();
    atomic_dec(&ctx->remaining);
}

static int ksu_pause_machine(int (*master_fn)(void *), void *master_arg)
{
    struct ksu_pause_machine_ctx ctx;
    int result;
    int other_cpus;

    might_sleep();

    cpu_hotplug_disable();
    barrier();
    other_cpus = num_online_cpus() - 1;
    if (other_cpus < 0)
        other_cpus = 0;

    if (!other_cpus) {
        result = master_fn(master_arg);
        goto done;
    }

    atomic_set(&ctx.entered, 0);
    WRITE_ONCE(ctx.release, KSU_PAUSE_SYNC_SPIN);
    atomic_set(&ctx.remaining, other_cpus);
    smp_wmb();

    smp_call_function(ksu_pause_machine_slave, &ctx, 0);
    while (atomic_read(&ctx.entered) != other_cpus)
        cpu_relax();
    smp_mb();

    result = master_fn(master_arg);

    smp_store_release(&ctx.release, KSU_PAUSE_SYNC_FREE);
    while (atomic_read(&ctx.remaining) > 0)
        cpu_relax();
    smp_mb();

done:
    cpu_hotplug_enable();
    return result;
}

#endif
