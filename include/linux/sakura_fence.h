/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * dma-fence helpers for the vendor drivers: fence->ops is RCU protected and
 * becomes NULL once a fence without a release or wait operation is signaled.
 */
#ifndef _LINUX_SAKURA_FENCE_H
#define _LINUX_SAKURA_FENCE_H

#include <linux/dma-fence.h>

static inline const char *sakura_fence_driver_name(struct dma_fence *fence)
{
	guard(rcu)();
	return (const char __force *)dma_fence_driver_name(fence);
}

static inline const char *sakura_fence_timeline_name(struct dma_fence *fence)
{
	guard(rcu)();
	return (const char __force *)dma_fence_timeline_name(fence);
}

static inline bool sakura_fence_signaled(struct dma_fence *fence)
{
	const struct dma_fence_ops *ops;

	if (dma_fence_test_signaled_flag(fence))
		return true;

	guard(rcu)();
	ops = rcu_dereference(fence->ops);
	return ops && ops->signaled && ops->signaled(fence);
}

#endif /* _LINUX_SAKURA_FENCE_H */
