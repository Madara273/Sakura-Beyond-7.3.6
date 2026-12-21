// SPDX-License-Identifier: GPL-2.0-only
/*
 * Publish Oplus UFS device information for the 5.4 procfs ABI.
 */

#include <linux/device/class.h>
#include <linux/init.h>
#include <linux/string.h>
#include <scsi/scsi_device.h>
#include <scsi/scsi_driver.h>
#include <scsi/scsi_host.h>
#include <scsi/scsi_proto.h>
#include <soc/oplus/device_info.h>
#include <ufs/ufshcd.h>

#define OPLUS_UFS_DEVICE_SCSI_WLUN \
	((UFS_UPIU_UFS_DEVICE_WLUN & ~UFS_UPIU_WLUN_ID) | SCSI_W_LUN_BASE)

static int oplus_ufs_add_device(struct device *dev)
{
	struct scsi_device *sdev = class_to_sdev(dev);
	static bool part_registered;
	static bool revision_registered;
	char vendor[9], part[17], revision[5];

	if (sdev->lun != OPLUS_UFS_DEVICE_SCSI_WLUN || sdev->type != TYPE_WLUN ||
	    strcmp(sdev->host->hostt->proc_name, UFSHCD) || !sdev->inquiry)
		return 0;

	strscpy(vendor, sdev->vendor, sizeof(vendor));
	strscpy(part, sdev->model, sizeof(part));
	strscpy(revision, sdev->rev, sizeof(revision));

	if (!part_registered) {
		part_registered = !register_device_proc("ufs", strim(part),
							 strim(vendor));
		if (!part_registered)
			dev_warn(dev, "Could not publish the UFS part number\n");
	}

	if (!revision_registered) {
		revision_registered = !register_device_proc("ufs_version",
							    strim(revision),
							    strim(vendor));
		if (!revision_registered)
			dev_warn(dev, "Could not publish the UFS firmware version\n");
	}

	return 0;
}

static struct class_interface oplus_ufs_interface = {
	.add_dev = oplus_ufs_add_device,
};

static int __init oplus_ufs_common_init(void)
{
	return scsi_register_interface(&oplus_ufs_interface);
}
late_initcall(oplus_ufs_common_init);
