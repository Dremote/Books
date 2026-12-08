// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2026, SGMicro Corporation
 *
 * SGMicro SGM795 Type-C Port Driver
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/interrupt.h>
#include <linux/gpio/consumer.h>
#include <linux/usb/tcpm.h>
#include <linux/regmap.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/consumer.h>
#include <linux/power_supply.h>
#include <linux/errno.h>
#include <linux/compiler_attributes.h>
#include "tcpci.h"

#define SGM795_VID					0x377e
#define SGM795_PID					0x0795

#define SGM795_VENDOR_ALERT_MASK	0x99
#define SGMICRO_CTRL2				0x9B
#define SGM795_SHUTDOWN_OFF			BIT(5)

#define SGM795_RST_CTRL				0xA0
#define SGM795_DRP_CTRL				0xA2
#define SGM795_DRP_DUTY				0xA3

struct sgm795_chip {
	struct tcpci_data data;
	struct tcpci *tcpci;
	struct device *dev;
	struct regulator *vbus;
	bool vbus_enabled;
	struct power_supply *vbus_psy;
	struct mutex lock;
};

static int __maybe_unused sgm795_read16(struct sgm795_chip *chip, unsigned int reg, u16 *val)
{
	return regmap_raw_read(chip->data.regmap, reg, val, sizeof(u16));
}

static int sgm795_write16(struct sgm795_chip *chip, unsigned int reg, u16 val)
{
	return regmap_raw_write(chip->data.regmap, reg, &val, sizeof(u16));
}

static int __maybe_unused sgm795_read8(struct sgm795_chip *chip, unsigned int reg, u8 *val)
{
	return regmap_raw_read(chip->data.regmap, reg, val, sizeof(u8));
}

static int sgm795_write8(struct sgm795_chip *chip, unsigned int reg, u8 val)
{
	return regmap_raw_write(chip->data.regmap, reg, &val, sizeof(u8));
}

static const struct regmap_config sgm795_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,

	.max_register = 0xFF, /* 0x80 .. 0xFF are vendor defined */
};

static struct sgm795_chip *tdata_to_sgm795(struct tcpci_data *tdata)
{
	return container_of(tdata, struct sgm795_chip, data);
}

static int sgm795_init(struct tcpci *tcpci, struct tcpci_data *tdata)
{
	int ret;
	struct sgm795_chip *chip = tdata_to_sgm795(tdata);

	/* exit shutdown mode */
	ret = sgm795_write8(chip, SGMICRO_CTRL2, SGM795_SHUTDOWN_OFF);
	if (ret < 0)
		return ret;
	mdelay(10);

	/* mask all vendor specific interrupts by default */
	ret = sgm795_write8(chip, SGM795_VENDOR_ALERT_MASK, 0x00);
	if (ret < 0)
		return ret;

	/*  tDRP : (51.2 + 6.4 * val) ms */
	ret = sgm795_write8(chip, SGM795_DRP_CTRL, 0x04);
	if (ret < 0)
		return ret;

	/* dcSRC.DRP : 33% */
	return sgm795_write16(chip, SGM795_DRP_DUTY, 330);
}

static int sgm795_start_drp_toggling(struct tcpci *tcpci,
				      struct tcpci_data *tdata,
				      enum typec_cc_status cc)
{
	// TODO

	return 0;
}

static int sgm795_set_vbus(struct tcpci *tcpci, struct tcpci_data *tdata, bool source, bool sink)
{
	struct sgm795_chip *chip = tdata_to_sgm795(tdata);
	int ret = 0;

	mutex_lock(&chip->lock);
	if (IS_ERR_OR_NULL(chip->vbus)) {
		dev_err(chip->dev, "can not get sgm795 regulator\n");
		mutex_unlock(&chip->lock);
		return -ENODEV;
	}

	if (source && !chip->vbus_enabled) {
		ret = regulator_enable(chip->vbus);
		if (!ret)
			chip->vbus_enabled = true;
		else
			goto out;
	} else if (!source && chip->vbus_enabled) {
		ret = regulator_disable(chip->vbus);
		if (!ret)
			chip->vbus_enabled = false;
		else
			goto out;
	}

	dev_info(chip->dev, "%s src %d snk %d\n", __func__, source, sink);
out:
	mutex_unlock(&chip->lock);
	if (ret)
		return ret;
	else
		/* Return a positive number to prevent subsequent TCPCI command in tcpci.c. */
		return 1;
}

static int sgm795_set_current_limit(struct tcpc_dev *tcpc, u32 max_ma, u32 mv)
{
	struct tcpci *tcpci = container_of(tcpc, struct tcpci, tcpc);
	struct sgm795_chip *chip = tdata_to_sgm795(tcpci->data);
	union power_supply_propval propval;

	if (IS_ERR_OR_NULL(chip->vbus_psy)) {
		dev_err(chip->dev, "can not get sgm795 psy\n");
		return -ENODEV;
	}

	dev_info(chip->dev, "%s %d mA\n", __func__, max_ma);

	propval.intval = (int)max_ma * 1000;
	return power_supply_set_property(chip->vbus_psy, POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT, &propval);
//	return regulator_set_current_limit(chip->vbus, 0, (int)max_ma * 1000);
}

static irqreturn_t sgm795_irq(int irq, void *dev_id)
{
	struct sgm795_chip *chip = dev_id;

	if (!chip->tcpci)
		return IRQ_HANDLED;

	return tcpci_irq(chip->tcpci);
}

static int sgm795_sw_reset(struct sgm795_chip *chip)
{
	int ret;

	ret = sgm795_write8(chip, SGM795_RST_CTRL, 0x01);
	if (ret < 0)
		return ret;

	return 0;
}

static int sgm795_check_revision(struct i2c_client *i2c)
{
	int ret;

	ret = i2c_smbus_read_word_data(i2c, TCPC_VENDOR_ID);
	if (ret < 0)
		return ret;
	if (ret != SGM795_VID) {
		dev_err(&i2c->dev, "vid is not correct, 0x%04x\n", ret);
		return -ENODEV;
	}
	ret = i2c_smbus_read_word_data(i2c, TCPC_PRODUCT_ID);
	if (ret < 0)
		return ret;
	if (ret != SGM795_PID) {
		dev_err(&i2c->dev, "pid is not correct, 0x%04x\n", ret);
		return -ENODEV;
	}
	return 0;
}

static int sgm795_probe(struct i2c_client *client,
			 const struct i2c_device_id *i2c_id)
{
	struct device *dev = &client->dev;
	struct sgm795_chip *chip;
	struct regulator *sgm_regulator;
	struct power_supply *vbus_psy = NULL;
	int ret;

	dev_info(dev, "sgm795 tcpci device probe entry!\n");

	ret = sgm795_check_revision(client);
	if (ret < 0) {
		dev_err(dev, "check vid/pid fail\n");
		return ret;
	}

	sgm_regulator = devm_regulator_get_optional(dev, "vbus");
	if (IS_ERR_OR_NULL(sgm_regulator)) {
		dev_err(dev, "can not get vbus-supply\n");
		return -EPROBE_DEFER;
	}
	dev_info(dev, "got vbus-supply!\n");

	vbus_psy = devm_power_supply_get_by_phandle(dev, "vbus-psy");
	if (IS_ERR_OR_NULL(vbus_psy)) {
		dev_err(dev, "can not get vbus-psy\n");
		return -EPROBE_DEFER;
	}
	dev_info(dev, "got vbus-psy!\n");

	chip = devm_kzalloc(dev, sizeof(*chip), GFP_KERNEL);
	if (!chip) {
		return -ENOMEM;
	}
	chip->dev = dev;
	chip->vbus = sgm_regulator;
	chip->vbus_psy = vbus_psy;
	chip->data.regmap = devm_regmap_init_i2c(client,
						 &sgm795_regmap_config);
	if (IS_ERR(chip->data.regmap))
		return PTR_ERR(chip->data.regmap);

	i2c_set_clientdata(client, chip);
	mutex_init(&chip->lock);

	ret = sgm795_sw_reset(chip);
	if (ret < 0)
		return ret;

	/* Disable chip interrupts before requesting irq */
	ret = sgm795_write16(chip, TCPC_ALERT_MASK, 0);
	if (ret < 0)
		return ret;

	chip->data.vbus_vsafe0v = 1;
	chip->data.TX_BUF_BYTE_x_hidden = 1;
	chip->data.init = sgm795_init;
	chip->data.start_drp_toggling = sgm795_start_drp_toggling;
	chip->data.set_vbus = sgm795_set_vbus;
	chip->tcpci = tcpci_register_port(chip->dev, &chip->data);
	if (IS_ERR_OR_NULL(chip->tcpci))
		return PTR_ERR(chip->tcpci);

	/* Provide standard input current limit function */
	chip->tcpci->tcpc.set_current_limit = sgm795_set_current_limit;

	ret = devm_request_threaded_irq(chip->dev, client->irq, NULL,
					sgm795_irq,
					IRQF_ONESHOT | IRQF_TRIGGER_LOW,
					dev_name(chip->dev), chip);
	if (ret < 0)
		return ret;
	enable_irq_wake(client->irq);

	dev_info(dev, "sgm795 tcpci device probe exit!\n");
	return 0;
}

static int sgm795_remove(struct i2c_client *client)
{
	struct sgm795_chip *chip = i2c_get_clientdata(client);

	tcpci_unregister_port(chip->tcpci);
	return 0;
}

static const struct i2c_device_id sgm795_id[] = {
	{ "sgm795", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, sgm795_id);

#ifdef CONFIG_OF
static const struct of_device_id sgm795_of_match[] = {
	{ .compatible = "sgm,sgm795_tcpc", },
	{},
};
MODULE_DEVICE_TABLE(of, sgm795_of_match);
#endif

static struct i2c_driver sgm795_i2c_driver = {
	.driver = {
		.name = "sgm795_tcpc",
		.of_match_table = of_match_ptr(sgm795_of_match),
	},
	.probe = sgm795_probe,
	.remove = sgm795_remove,
	.id_table = sgm795_id,
};
module_i2c_driver(sgm795_i2c_driver);

MODULE_DESCRIPTION("SGM795 USB Type-C Port Controller Interface Driver");
MODULE_LICENSE("GPL");
