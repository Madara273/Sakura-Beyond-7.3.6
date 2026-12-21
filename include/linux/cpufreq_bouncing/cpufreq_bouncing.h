// SPDX-License-Identifier: GPL-2.0-only
#ifndef __CPUFREQ_BOUNCING_H__
#define __CPUFREQ_BOUNCING_H__

#include <linux/cpufreq.h>

#ifdef CONFIG_OPLUS_FEATURE_CPUFREQ_BOUNCING
/* true when the cap moved, so the governor has to re-evaluate */
bool cb_update(struct cpufreq_policy *pol, u64 time);
unsigned int cb_cap(struct cpufreq_policy *pol, unsigned int freq);
#else
static inline bool cb_update(struct cpufreq_policy *pol, u64 time) { return false; }
static inline unsigned int cb_cap(struct cpufreq_policy *pol, unsigned int freq) { return freq; }
#endif

#endif
