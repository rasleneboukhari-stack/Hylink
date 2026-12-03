// SPDX-License-Identifier: GPL-2.0
/*
 * Temperature sensor with TMP102 registers on I2C, shown through hwmon:
 *   /sys/class/hwmon/hwmonN/temp1_input   milli-degrees Celsius (25000 = 25 C)
 *
 * Every read asks the chip; nothing is kept in memory, so there is nothing to lock.
 */
#include <linux/hwmon.h>
#include <linux/i2c.h>
#include <linux/math.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>

#define HYLINK_REG_TEMP 0x00

/* 1. Read the chip. Returns 0 and the temperature, or a negative error. */
static int hylink_sensor_read_temp(struct i2c_client *client, long *milli_c)
{
	/*
	 * The chip sends the high byte first, SMBus words are low byte first: "swapped" puts it
	 * right. Negative result = the transfer failed (never a temperature).
	 */
	s32 word = i2c_smbus_read_word_swapped(client, HYLINK_REG_TEMP);
	s16 steps;

	if (word < 0)
		return word;

	/* 12-bit two's complement in the upper bits; s16 first, so the shift keeps the sign. */
	steps = (s16)word;
	steps >>= 4;
	*milli_c = DIV_ROUND_CLOSEST(steps * 125, 2);	/* one step = 62.5 milli-degrees */
	return 0;
}

/* 2. hwmon: which files exist, and what happens when one is read. */
static umode_t hylink_sensor_is_visible(const void *data, enum hwmon_sensor_types type, u32 attr, int channel)
{
	return type == hwmon_temp && attr == hwmon_temp_input ? 0444 : 0;	/* read-only */
}

static int hylink_sensor_read(struct device *dev, enum hwmon_sensor_types type, u32 attr, int channel, long *value)
{
	if (type != hwmon_temp || attr != hwmon_temp_input)
		return -EOPNOTSUPP;
	return hylink_sensor_read_temp(dev_get_drvdata(dev), value);
}

static const struct hwmon_ops hylink_sensor_ops = {
	.is_visible = hylink_sensor_is_visible,
	.read = hylink_sensor_read,
};

static const struct hwmon_channel_info * const hylink_sensor_channels[] = {
	HWMON_CHANNEL_INFO(temp, HWMON_T_INPUT),
	NULL
};

static const struct hwmon_chip_info hylink_sensor_chip = {
	.ops = &hylink_sensor_ops,
	.info = hylink_sensor_channels,
};

/* 3. Called for each chip found. devm_ = removed automatically, so no remove() is needed. */
static int hylink_sensor_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct device *hwmon;
	long milli_c;
	int err;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_SMBUS_READ_WORD_DATA))
		return dev_err_probe(dev, -EOPNOTSUPP, "adapter cannot read words\n");

	/* One read now: a missing chip must fail here, not later in every read. */
	err = hylink_sensor_read_temp(client, &milli_c);
	if (err)
		return dev_err_probe(dev, err, "no answer from the sensor\n");

	hwmon = devm_hwmon_device_register_with_info(dev, "hylink_sensor", client, &hylink_sensor_chip, NULL);
	return PTR_ERR_OR_ZERO(hwmon);
}

/* 4. The names this driver answers to: device tree, and new_device in sysfs. */
static const struct of_device_id hylink_sensor_of_match[] = {
	{ .compatible = "hylink,sensor" },
	{ }
};
MODULE_DEVICE_TABLE(of, hylink_sensor_of_match);

static const struct i2c_device_id hylink_sensor_id[] = {
	{ "hylink_sensor" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, hylink_sensor_id);

static struct i2c_driver hylink_sensor_driver = {
	.driver = {
		.name = "hylink_sensor",
		.of_match_table = hylink_sensor_of_match,
	},
	.probe = hylink_sensor_probe,
	.id_table = hylink_sensor_id,
};
module_i2c_driver(hylink_sensor_driver);

MODULE_DESCRIPTION("HyLink temperature sensor (TMP102 registers)");
MODULE_AUTHOR("HyLink");
MODULE_LICENSE("GPL");
