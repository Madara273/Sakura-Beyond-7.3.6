/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Helpers that Linux 7.3 no longer has and the Lahaina vendor drivers still
 * call. Included before every vendor source file by scripts/Makefile.lib.
 */
#ifndef _LINUX_SAKURA_COMPAT_H
#define _LINUX_SAKURA_COMPAT_H

#ifndef __ASSEMBLY__
#include <linux/device.h>
#include <linux/hex.h>
#include <linux/hrtimer.h>
#include <linux/hrtimer_bases.h>
#include <linux/idr.h>
#include <linux/irqdomain.h>
#include <linux/of.h>
#include <linux/string.h>
#include <linux/timer.h>

/* wakeup sources embedded in driver structures */
void wakeup_source_add(struct wakeup_source *ws);
void wakeup_source_remove(struct wakeup_source *ws);

void gpio_free(unsigned int gpio);
static inline void sakura_gpio_free(void *gpio)
{
	gpio_free((long)gpio);
}

/* [start, end) range, end == 0 means no limit */
static inline int ida_simple_get(struct ida *ida, unsigned int start,
				 unsigned int end, gfp_t gfp)
{
	return ida_alloc_range(ida, start, end ? end - 1 : INT_MAX, gfp);
}

static inline struct irq_domain *
irq_domain_add_linear(struct device_node *np, unsigned int size,
		      const struct irq_domain_ops *ops, void *host_data)
{
	return irq_domain_create_linear(of_fwnode_handle(np), size, ops, host_data);
}

static inline struct irq_domain *
irq_domain_add_tree(struct device_node *np, const struct irq_domain_ops *ops,
		    void *host_data)
{
	return irq_domain_create_tree(of_fwnode_handle(np), ops, host_data);
}

static inline struct irq_domain *
irq_domain_add_simple(struct device_node *np, unsigned int size,
		      unsigned int first_irq, const struct irq_domain_ops *ops,
		      void *host_data)
{
	return irq_domain_create_simple(of_fwnode_handle(np), size, first_irq,
					ops, host_data);
}

/* Copy up to n bytes and pad with zeroes; no terminator when src fills dst. */
static inline char *sakura_strncpy(char *dst, const char *src, size_t n)
{
	size_t len = strnlen(src, n);

	memcpy(dst, src, len);
	memset(dst + len, 0, n - len);
	return dst;
}
/* Request a GPIO without touching its direction */
#define sakura_devm_gpio_request(dev, gpio, label)			\
({									\
	int __gpio = (gpio);						\
	int __ret = gpio_request(__gpio, label);			\
									\
	if (!__ret)							\
		__ret = devm_add_action_or_reset(dev, sakura_gpio_free,	\
						 (void *)(long)__gpio);	\
	__ret;								\
})

/* The core no longer keeps unused clocks on until all consumers are ready */
#define CLK_DONT_HOLD_STATE	0

#undef strncpy
#define strncpy(dst, src, n) sakura_strncpy(dst, src, n)
#endif /* __ASSEMBLY__ */
/* the GPIO table entry that the GPIO core dropped */
struct gpio {
	unsigned int gpio;
	unsigned long flags;
	const char *label;
};

#endif /* _LINUX_SAKURA_COMPAT_H */
