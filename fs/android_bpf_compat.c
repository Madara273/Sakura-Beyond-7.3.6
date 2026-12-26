// SPDX-License-Identifier: GPL-2.0-only

#include <linux/cred.h>
#include <linux/dcache.h>
#include <linux/fs.h>
#include <linux/sizes.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/vmalloc.h>

#include "internal.h"

#define BPF_RELEASE_SERIES __stringify(LINUX_VERSION_MAJOR) "." \
			   __stringify(LINUX_VERSION_PATCHLEVEL)

static void fix_bpf_property(char *props, char __user *buf, loff_t offset,
			     size_t count)
{
	char *line, *rest = props;

	while ((line = strsep(&rest, "\n"))) {
		const char *release = BPF_RELEASE_SERIES "." __stringify(LINUX_VERSION_SUBLEVEL);
		unsigned int major, minor;
		loff_t value_offset, start, end;
		char *value = strchr(line, '=');
		size_t len, release_len;

		if (!value)
			continue;
		*value++ = '\0';
		if (strcmp(strim(line), "ro.bpf.kver_override"))
			continue;

		value = skip_spaces(value);
		len = strlen(value);
		if (sscanf(value, "%u.%u", &major, &minor) != 2 ||
		    major > 5 || (major == 5 && minor >= 15))
			continue;
		if (len < strlen(release))
			release = BPF_RELEASE_SERIES;
		release_len = strlen(release);
		if (len < release_len)
			continue;

		value_offset = value - props;
		start = max(offset, value_offset);
		end = min(offset + (loff_t)count, value_offset + (loff_t)len);
		if (start >= end)
			continue;

		/* Keep file offsets intact, including reads split across this value. */
		memcpy(value, release, release_len);
		memset(value + release_len, ' ', len - release_len);
		if (copy_to_user(buf + (start - offset), props + start, end - start))
			return;
		pr_notice_once("Android BPF: using %s instead of a legacy product override\n",
			       release);
	}
}

void android_bpf_fix_product_prop(struct file *file, char __user *buf,
				 loff_t offset, size_t count)
{
	char path_buf[64], *path, *props;
	loff_t pos = 0, size;

	if (LINUX_VERSION_MAJOR < 5 ||
	    (LINUX_VERSION_MAJOR == 5 && LINUX_VERSION_PATCHLEVEL < 15) ||
	    !uid_eq(current_euid(), GLOBAL_ROOT_UID) || offset < 0 ||
	    !S_ISREG(file_inode(file)->i_mode))
		return;

	path = d_path(&file->f_path, path_buf, sizeof(path_buf));
	if (IS_ERR(path) || (strcmp(path, "/product/etc/build.prop") &&
			     strcmp(path, "/product/build.prop") &&
			     strcmp(path, "/system/product/etc/build.prop") &&
			     strcmp(path, "/system/product/build.prop")))
		return;

	size = i_size_read(file_inode(file));
	if (size <= offset || size > SZ_64K)
		return;

	props = kvmalloc(size + 1, GFP_KERNEL);
	if (!props)
		return;
	if (kernel_read(file, props, size, &pos) == size) {
		props[size] = '\0';
		fix_bpf_property(props, buf, offset, count);
	}
	kvfree(props);
}
