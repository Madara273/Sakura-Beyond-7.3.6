// SPDX-License-Identifier: GPL-2.0-only
#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/cpu.h>
#include <linux/kernel.h>
#include <linux/math64.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/jiffies.h>
#include <linux/cpufreq.h>
#include <linux/spinlock.h>

#define NSEC_TO_MSEC(val) (val / NSEC_PER_MSEC)
#define MSEC_TO_NSEC(val) (val * NSEC_PER_MSEC)
#define NR_FREQ 32
#define CLUS_MAX 3

struct cpufreq_bouncing {
	/* statistics */
	u64 last_ts;
	u64 last_freq_update_ts;
	u64 acc;

	/* restriction */
	int limit_freq;
	int limit_level;
	u64 limit_thres;

	/* freqs */
	int freq_sorting;
	int freq_levels;
	unsigned int freqs[NR_FREQ]; // quick mapping

	/* config */
	bool enable;
	int cur_level;

	/* config: ceil */
	int max_level;
	int down_speed;
	s64 down_limit_ns;
	unsigned int max_freq;

	/* config: floor */
	int min_level;
	int up_speed;
	s64 up_limit_ns;
	unsigned int min_freq;
} cb_stuff[CLUS_MAX] = {
	/* silver */
	{
		.freqs[0 ... NR_FREQ - 1] = UINT_MAX,
	},
	/* gold */
	{
		.enable        = true,
		.down_limit_ns = 50 * NSEC_PER_MSEC,
		.up_limit_ns   = 50 * NSEC_PER_MSEC,
		.limit_thres   = 30 * NSEC_PER_MSEC,
		.limit_freq    = 2112000,
		.limit_level   = 12,
		.down_speed    = 2,
		.up_speed      = 1,
		.freqs[0 ... NR_FREQ - 1] = UINT_MAX,
	},
	/* gold prime */
	{
		.enable        = true,
		.down_limit_ns = 50 * NSEC_PER_MSEC,
		.up_limit_ns   = 50 * NSEC_PER_MSEC,
		.limit_thres   = 30 * NSEC_PER_MSEC,
		.limit_freq    = 2380800,
		.limit_level   = 13,
		.down_speed    = 2,
		.up_speed      = 1,
		.freqs[0 ... NR_FREQ - 1] = UINT_MAX,
	}
};

/* init config */
static bool enable;
module_param_named(enable, enable, bool, 0644);

static bool debug;
module_param_named(debug, debug, bool, 0644);

static unsigned int decay = 80;
module_param_named(decay, decay, uint, 0644);

static DEFINE_PER_CPU(struct cpufreq_bouncing*, cbs);

static int cb_pol_idx;

static bool cb_switch;
static DEFINE_RAW_SPINLOCK(cb_lock);

static inline struct cpufreq_bouncing* cb_get(int cpu)
{
	if (likely(smp_load_acquire(&cb_switch)))
		return per_cpu(cbs, cpu);

	return NULL;
}

/* module parameters */
static int cb_config_store(const char *buf, const struct kernel_param *kp)
{
	/*
		for limit_thres, down/up limit will use ms as unit
		format:
		echo "2,0,5,3000,3,2000,3,2000" > config
	 */
	struct pack {
		int clus;
		int enable;

		int limit_level;
		u64 limit_thres_ms;

		int down_speed;
		s64 down_limit_ms;

		int up_speed;
		s64 up_limit_ms;
	} v;
	struct cpufreq_bouncing *cb;
	unsigned long flags;

	if (READ_ONCE(debug))
		pr_info("%s\n", buf);

	if (sscanf(buf, "%d,%d,%d,%llu,%d,%lld,%d,%lld\n",
		&v.clus,
		&v.enable,
		&v.limit_level,
		&v.limit_thres_ms,
		&v.down_speed,
		&v.down_limit_ms,
		&v.up_speed,
		&v.up_limit_ms) != 8)
		goto out;

	if (!smp_load_acquire(&cb_switch) ||
	    v.clus < 0 || v.clus >= cb_pol_idx || (v.enable != 0 && v.enable != 1))
		goto out;

	cb = &cb_stuff[v.clus];

	if (v.limit_level < 0 || v.limit_level > cb->max_level)
		goto out;

	if (v.down_speed < 0 || v.down_speed > cb->freq_levels)
		goto out;

	if (v.up_speed < 0 || v.up_speed > cb->freq_levels)
		goto out;

	if (v.down_limit_ms < 0 || v.up_limit_ms < 0 ||
		v.limit_thres_ms > U64_MAX / NSEC_PER_MSEC ||
	    v.down_limit_ms > S64_MAX / NSEC_PER_MSEC ||
	    v.up_limit_ms > S64_MAX / NSEC_PER_MSEC)
		goto out;

	raw_spin_lock_irqsave(&cb_lock, flags);
	cb->cur_level = cb->max_level;
	cb->last_ts = 0;
	cb->last_freq_update_ts = 0;
	cb->acc = 0;
	cb->limit_level = v.limit_level;
	cb->limit_freq = cb->freqs[cb->limit_level];
	cb->limit_thres = MSEC_TO_NSEC(v.limit_thres_ms);
	cb->down_speed = v.down_speed;
	cb->down_limit_ns = MSEC_TO_NSEC(v.down_limit_ms);
	cb->up_speed = v.up_speed;
	cb->up_limit_ns = MSEC_TO_NSEC(v.up_limit_ms);
	cb->enable = v.enable;
	raw_spin_unlock_irqrestore(&cb_lock, flags);

	return 0;
out:
	return -EINVAL;
}

static struct kernel_param_ops cb_config_ops = {
	.set = cb_config_store,
};
module_param_cb(config, &cb_config_ops, NULL, 0220);

static int cb_dump_show(char *buf, const struct kernel_param *kp)
{
	struct cpufreq_bouncing snapshot, *cb = &snapshot;
	unsigned long flags;
	int i, j, cnt = 0;

	if (!smp_load_acquire(&cb_switch))
		return -ENODEV;

	for (i = 0; i < min(CLUS_MAX, cb_pol_idx); ++i) {
		raw_spin_lock_irqsave(&cb_lock, flags);
		snapshot = cb_stuff[i];
		raw_spin_unlock_irqrestore(&cb_lock, flags);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "=====\n");
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "clus %d\n", i);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "last_ts: %llu\n", cb->last_ts);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "last_freq_update_ts: %llu\n", cb->last_freq_update_ts);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "acc: %llu\n", cb->acc);

		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "limit_freq: %d\n", cb->limit_freq);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "limit_level: %d\n", cb->limit_level);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "limit_thres: %llu\n", cb->limit_thres);

		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "enable: %d\n", cb->enable);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "cur_level: %d\n", cb->cur_level);

		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "max_freq: %u %d\n", cb->max_freq, cb->max_level);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "down_speed: %d\n", cb->down_speed);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "down_limit_ns: %lld\n", cb->down_limit_ns);

		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "min_freq: %u %d\n", cb->min_freq, cb->min_level);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "up_speed: %d\n", cb->up_speed);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "up_limit_ns: %lld\n", cb->up_limit_ns);

		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "freq_sorting: %d\n", cb->freq_sorting);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "freq_levels: %d\n", cb->freq_levels);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "freq idx:");
		for (j = 0; j < cb->freq_levels; ++j)
			cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "\t%u", j);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "\n");
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "freq clk:");
		for (j = 0; j < cb->freq_levels; ++j)
			cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "\t%u", cb->freqs[j]);
		cnt += scnprintf(buf + cnt, PAGE_SIZE - cnt, "\n");
	}

	return cnt;
}

static struct kernel_param_ops cb_dump_ops = {
	.get = cb_dump_show,
};
module_param_cb(dump, &cb_dump_ops, NULL, 0444);


unsigned int cb_cap(struct cpufreq_policy *pol, unsigned int freq)
{
	struct cpufreq_bouncing *cb;
	unsigned long flags;

	if (!READ_ONCE(enable) || !pol->fast_switch_enabled)
		return freq;

	cb = cb_get(cpumask_first(pol->related_cpus));
	if (!cb)
		return freq;

	raw_spin_lock_irqsave(&cb_lock, flags);
	if (cb->enable)
		freq = min(freq, cb->freqs[cb->cur_level]);
	raw_spin_unlock_irqrestore(&cb_lock, flags);

	return freq;
}

bool cb_update(struct cpufreq_policy *pol, u64 time)
{
	struct cpufreq_bouncing *cb;
	unsigned long flags;
	u64 delta, update_delta;
	bool changed = false;
	int cpu, old_level;

	if (!READ_ONCE(enable) || !pol->fast_switch_enabled)
		return false;

	cpu = cpumask_first(pol->related_cpus);
	cb = cb_get(cpu);

	if (unlikely(!cb))
		return false;

	raw_spin_lock_irqsave(&cb_lock, flags);
	if (!cb->enable || time <= cb->last_ts)
		goto unlock;

	/* for first update */
	if (unlikely(!cb->last_ts))
		cb->last_ts = cb->last_freq_update_ts = time;

	delta = time - cb->last_ts;
	update_delta = time - cb->last_freq_update_ts;

	/* check cpufreq */
	if (pol->cur >= cb->limit_freq) {
		/* accumulate delta time */
		cb->acc = min(cb->acc, cb->limit_thres) +
			  min(delta, U64_MAX - min(cb->acc, cb->limit_thres));
	} else {
		/* decay accumulate time */
		cb->acc = mul_u64_u32_div(cb->acc, min(READ_ONCE(decay), 100U), 100);
	}

	old_level = cb->cur_level;

	/* check if need to update limitation */
	if (cb->acc >= cb->limit_thres) {
		/* check last update */
		if (update_delta >= cb->down_limit_ns) {
			cb->cur_level -= cb->down_speed;
			cb->last_freq_update_ts = time;
		}
	} else {
		/* check last update */
		if (update_delta >= cb->up_limit_ns) {
			cb->cur_level += cb->up_speed;
			cb->last_freq_update_ts = time;
		}
	}

	/* cap level */
	cb->cur_level = max(cb->limit_level, min(cb->cur_level, cb->max_level));

	if (READ_ONCE(debug))
		pr_debug("cpu %d update: ts now %llu last %llu last_update %llu delta %llu update_d %llu cur %u acc %llu, cur_level %d\n",
			cpu,
			NSEC_TO_MSEC(time),
			NSEC_TO_MSEC(cb->last_ts),
			NSEC_TO_MSEC(cb->last_freq_update_ts),
			NSEC_TO_MSEC(delta),
			NSEC_TO_MSEC(update_delta),
			pol->cur,
			NSEC_TO_MSEC(cb->acc),
			cb->cur_level);

	cb->last_ts = time;

	changed = cb->cur_level != old_level;
unlock:
	raw_spin_unlock_irqrestore(&cb_lock, flags);
	return changed;
}

static int cb_setup_cluster(struct cpufreq_bouncing *cb,
			    struct cpufreq_policy *policy)
{
	struct cpufreq_frequency_table *entry;
	int count = 0;

	if (!policy->freq_table ||
	    policy->freq_table_sorted != CPUFREQ_TABLE_SORTED_ASCENDING)
		return -EINVAL;

	cpufreq_for_each_valid_entry(entry, policy->freq_table) {
		if (count == ARRAY_SIZE(cb->freqs))
			return -E2BIG;
		cb->freqs[count++] = entry->frequency;
	}
	if (!count)
		return -EINVAL;

	cb->freq_sorting = policy->freq_table_sorted;
	cb->freq_levels = count;
	cb->max_level = count - 1;
	cb->cur_level = cb->max_level;
	cb->max_freq = cb->freqs[cb->max_level];
	cb->min_freq = cb->freqs[0];
	cb->limit_level = min(cb->limit_level, cb->max_level);
	return 0;
}

static int __init cb_init(void)
{
	struct cpufreq_policy *policy;
	struct cpufreq_bouncing *cb;
	unsigned int cpu, member;
	int ret = 0;

	cpus_read_lock();
	for_each_possible_cpu(cpu) {
		if (per_cpu(cbs, cpu))
			continue;
		if (cb_pol_idx == ARRAY_SIZE(cb_stuff)) {
			ret = -E2BIG;
			break;
		}

		policy = cpufreq_cpu_get(cpu);
		if (!policy) {
			ret = -ENODEV;
			break;
		}
		cb = &cb_stuff[cb_pol_idx];
		ret = cb_setup_cluster(cb, policy);
		if (!ret) {
			for_each_cpu(member, policy->related_cpus)
				per_cpu(cbs, member) = cb;
			cb_pol_idx++;
		}
		cpufreq_cpu_put(policy);
		if (ret)
			break;
	}
	cpus_read_unlock();
	smp_store_release(&cb_switch, !ret);
	if (ret)
		pr_warn("CPU frequency tables unavailable: %pe\n", ERR_PTR(ret));
	return ret;
}
late_initcall(cb_init);
