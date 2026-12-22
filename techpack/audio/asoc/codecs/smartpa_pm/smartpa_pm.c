/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2018-2020 Oplus. All rights reserved.
 */
#include <sound/core.h>
#include <sound/soc.h>
#include <dsp/q6afe-v2.h>

#include "smartpa_pm.h"

static const char * const smartpa_pm_ctrl_text[] = {"Off", "On"};
static SOC_ENUM_SINGLE_EXT_DECL(smartpa_pm_ctrl_enum, smartpa_pm_ctrl_text);

static int smartpa_pm_ctrl_put(struct snd_kcontrol *kcontrol,
			       struct snd_ctl_elem_value *ucontrol)
{
	unsigned int value = ucontrol->value.enumerated.item[0];

	if (value >= ARRAY_SIZE(smartpa_pm_ctrl_text))
		return -EINVAL;

	return afe_smartpa_pm_set_state(value);
}

static int smartpa_pm_result_get(struct snd_kcontrol *kcontrol,
				 struct snd_ctl_elem_value *ucontrol)
{
	struct afe_smartpa_pm_result result;
	int ret;

	ret = afe_smartpa_pm_get_result(&result);
	if (ret)
		return ret;

	ucontrol->value.integer.value[0] = result.left;
	ucontrol->value.integer.value[1] = result.right;
	return 0;
}

static int smartpa_pm_result_ctl(struct snd_kcontrol *kcontrol,
			       struct snd_ctl_elem_info *uinfo)
{
	uinfo->type = SNDRV_CTL_ELEM_TYPE_INTEGER;
	uinfo->count = 2;
	uinfo->value.integer.min = 0;
	uinfo->value.integer.max = 0x7fffffff; /* 32 bit value,  */

	return 0;
}

static const struct snd_kcontrol_new smartpa_pm_controls[] = {
	SOC_ENUM_EXT("SMARTPA_PM_STATE", smartpa_pm_ctrl_enum,
					NULL, smartpa_pm_ctrl_put),
	{
		.iface = SNDRV_CTL_ELEM_IFACE_MIXER,
		.name = "SMARTPA_PM_RESULT",
		.access = SNDRV_CTL_ELEM_ACCESS_READ,
		.info = smartpa_pm_result_ctl,
		.get = smartpa_pm_result_get
	},
};

void add_smartpa_pm_controls(struct snd_soc_component *component)
{
	unsigned int i;
	int ret;

	/* A stereo pair shares these card-wide controls. */
	for (i = 0; i < ARRAY_SIZE(smartpa_pm_controls); i++) {
		if (snd_soc_card_get_kcontrol(component->card,
					     smartpa_pm_controls[i].name))
			continue;

		ret = snd_soc_add_card_controls(component->card,
					       &smartpa_pm_controls[i], 1);
		if (ret)
			dev_err(component->dev, "Failed to add shared control %s: %d\n",
				smartpa_pm_controls[i].name, ret);
	}
}
