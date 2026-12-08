// SPDX-License-Identifier: GPL-2.0
/*
* Copyright (c) 2020 MediaTek Inc.
*/

#include <linux/module.h>
#include <linux/device.h>
#include <linux/slab.h>
#include <linux/i2c.h>
#include <linux/of_gpio.h>
#include <linux/delay.h>
#include <linux/interrupt.h>
#include <linux/sched/clock.h>
#include <linux/version.h>

#include "inc/tcpci.h"
#include "inc/tcpci_typec.h"

#if IS_ENABLED(CONFIG_RT_REGMAP)
#include "inc/rt-regmap.h"
#endif /* CONFIG_RT_REGMAP */

#define SGM41548_DRV_VERSION					"2.0.31_MTK"
#define SGM41548_VID						0x377e
#define SGM41548_PID						0x0548

#define ENABLE_SGMPD_DBG	1
#if ENABLE_SGMPD_DBG
#define SGMPD_INFO(format, args...) \
	pd_dbg_info("TCPC-HAL:%s() line-%d: " format, __func__, __LINE__, ##args)
#else
#define SGMPD_INFO(foramt, args...)
#endif

/* SGM41548 Vendor Defined Registers */
#define SGM41548_REG_VENDOR_STATUS				(0x97)
#define SGM41548_REG_VENDOR_ALERT				(0x98)
#define SGM41548_REG_VENDOR_ALERT_MASK				(0x99)
#define SGM41548_REG_SG_SHUTDOWN				(0x9B)
#define SGM41548_REG_RESET_CTRL					(0xA0)
#define SGM41548_REG_TDRP					(0xA2)
#define SGM41548_REG_DCSRCDRP					(0xA3)
#define SGM41548_REG_PD_WDT					(0xA5)

/*
* SGM41548_REG_VENDOR_STATUS					(0x97)
*/
#define SGM41548_TDIE_OTP_STATUS				BIT(4)
#define SGM41548_CC_OVP_STATUS					BIT(2)
#define SGM41548_VSAFE0V_STATUS					BIT(1)

/*
* SGM41548_REG_VENDOR_ALERT					(0x98)
*/
#define SGM41548_INT_RA_DETACH					BIT(5)
#define SGM41548_INT_TDIE_OTP					BIT(4)
#define SGM41548_INT_CC_OVP					BIT(2)
#define SGM41548_INT_VSAFE0V					BIT(1)

/*
* SGM41548_REG_VENDOR_ALERT_MASK				(0x99)
*/
#define SGM41548_M_RA_DETACH					BIT(5)
#define SGM41548_M_TDIE_OTP					BIT(4)
#define SGM41548_M_CC_OVP					BIT(2)
#define SGM41548_M_VSAFE0V					BIT(1)

/*
* SGM41548_REG_SG_SHUTDOWN					(0x9B)
*/
#define SGM41548_SHUTDOWN_OFF					BIT(5)

/*
* SGM41548_REG_RESET_CTRL					(0xA0)
*/
#define SGM41548_CABLE_RESET_CTRL				BIT(5)
#define SGM41548_HARD_RESET_CTRL				BIT(4)
#define SGM41548_SOFT_RESET					BIT(0)

/*
* SGM41548_REG_PD_WDT						(0xA5)
*/
#define SGM41548_WDT						GENMASK(2, 0)

struct sgm41548_chip {
	struct i2c_client *client;
	struct device *dev;
#if IS_ENABLED(CONFIG_RT_REGMAP)
	struct rt_regmap_device *m_dev;
#endif /* CONFIG_RT_REGMAP */
	struct semaphore io_lock;
	struct tcpc_desc *tcpc_desc;
	struct tcpc_device *tcpc;

	int irq_gpio;
	int irq;
	int chip_id;
};

#if IS_ENABLED(CONFIG_RT_REGMAP)
RT_REG_DECL(TCPC_V10_REG_VID, 2, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_PID, 2, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_DID, 2, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_TYPEC_REV, 2, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_PD_REV, 2, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_PDIF_REV, 2, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_ALERT, 2, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_ALERT_MASK, 5, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_TCPC_CTRL, 1, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_ROLE_CTRL, 1, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_FAULT_CTRL, 1, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_POWER_CTRL, 1, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_CC_STATUS, 1, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_POWER_STATUS, 1, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_FAULT_STATUS, 1, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_EXT_STATUS, 1, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_COMMAND, 1, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_MSG_HDR_INFO, 1, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_RX_DETECT, 1, RT_NORMAL, {});
RT_REG_DECL(TCPC_V10_REG_RX_BYTE_CNT, 32, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_TRANSMIT, 1, RT_VOLATILE, {});
RT_REG_DECL(TCPC_V10_REG_TX_BYTE_CNT, 31, RT_NORMAL, {});
/* Vendor Specific Registers */
RT_REG_DECL(SGM41548_REG_VENDOR_STATUS, 1, RT_VOLATILE, {});
RT_REG_DECL(SGM41548_REG_VENDOR_ALERT, 1, RT_VOLATILE, {});
RT_REG_DECL(SGM41548_REG_VENDOR_ALERT_MASK, 1, RT_VOLATILE, {});
RT_REG_DECL(SGM41548_REG_SG_SHUTDOWN, 1, RT_VOLATILE, {});
RT_REG_DECL(SGM41548_REG_RESET_CTRL, 1, RT_VOLATILE, {});
RT_REG_DECL(SGM41548_REG_TDRP, 1, RT_NORMAL, {});
RT_REG_DECL(SGM41548_REG_DCSRCDRP, 1, RT_NORMAL, {});
RT_REG_DECL(SGM41548_REG_PD_WDT, 1, RT_NORMAL, {});

static const rt_register_map_t sgm41548_chip_regmap[] = {
	RT_REG(TCPC_V10_REG_VID),
	RT_REG(TCPC_V10_REG_PID),
	RT_REG(TCPC_V10_REG_DID),
	RT_REG(TCPC_V10_REG_TYPEC_REV),
	RT_REG(TCPC_V10_REG_PD_REV),
	RT_REG(TCPC_V10_REG_PDIF_REV),
	RT_REG(TCPC_V10_REG_ALERT),
	RT_REG(TCPC_V10_REG_ALERT_MASK),
	RT_REG(TCPC_V10_REG_TCPC_CTRL),
	RT_REG(TCPC_V10_REG_ROLE_CTRL),
	RT_REG(TCPC_V10_REG_FAULT_CTRL),
	RT_REG(TCPC_V10_REG_POWER_CTRL),
	RT_REG(TCPC_V10_REG_CC_STATUS),
	RT_REG(TCPC_V10_REG_POWER_STATUS),
	RT_REG(TCPC_V10_REG_FAULT_STATUS),
	RT_REG(TCPC_V10_REG_EXT_STATUS),
	RT_REG(TCPC_V10_REG_COMMAND),
	RT_REG(TCPC_V10_REG_MSG_HDR_INFO),
	RT_REG(TCPC_V10_REG_RX_DETECT),
	RT_REG(TCPC_V10_REG_RX_BYTE_CNT),
	RT_REG(TCPC_V10_REG_TRANSMIT),
	RT_REG(TCPC_V10_REG_TX_BYTE_CNT),
	/* Vendor Specific Registers */
	RT_REG(SGM41548_REG_VENDOR_STATUS),
	RT_REG(SGM41548_REG_VENDOR_ALERT),
	RT_REG(SGM41548_REG_VENDOR_ALERT_MASK),
	RT_REG(SGM41548_REG_SG_SHUTDOWN),
	RT_REG(SGM41548_REG_RESET_CTRL),
	RT_REG(SGM41548_REG_TDRP),
	RT_REG(SGM41548_REG_DCSRCDRP),
	RT_REG(SGM41548_REG_PD_WDT),
};
#define SGM41548_CHIP_REGMAP_SIZE ARRAY_SIZE(sgm41548_chip_regmap)
#endif /* CONFIG_RT_REGMAP */

#define SGM41548_I2C_RETRY_CNT	5
static int sgm41548_read_device(void *client, u32 reg, int len, void *dst)
{
	struct i2c_client *i2c = client;
	struct sgm41548_chip *chip = i2c_get_clientdata(i2c);
	struct tcpc_device *tcpc = chip->tcpc;
	int ret = 0, count = SGM41548_I2C_RETRY_CNT;

	atomic_inc(&tcpc->suspend_pending);
	wait_event_interruptible(tcpc->resume_wait_que, !chip->dev->parent->power.is_suspended);
	while (1) {
		ret = i2c_smbus_read_i2c_block_data(i2c, reg, len, dst);
		if (ret < 0 && count > 1)
			count--;
		else
			break;
		udelay(100);
	}
	atomic_dec_if_positive(&tcpc->suspend_pending);
	return ret;
}

static int sgm41548_write_device(void *client, u32 reg, int len, const void *src)
{
	struct i2c_client *i2c = client;
	struct sgm41548_chip *chip = i2c_get_clientdata(i2c);
	struct tcpc_device *tcpc = chip->tcpc;
	int ret = 0, count = SGM41548_I2C_RETRY_CNT;

	atomic_inc(&tcpc->suspend_pending);
	wait_event_interruptible(tcpc->resume_wait_que, !chip->dev->parent->power.is_suspended);
	while (1) {
		ret = i2c_smbus_write_i2c_block_data(i2c, reg, len, src);
		if (ret < 0 && count > 1)
			count--;
		else
			break;
		udelay(100);
	}
	atomic_dec_if_positive(&tcpc->suspend_pending);
	return ret;
}

static int sgm41548_reg_read(struct i2c_client *i2c, u8 reg, u8 *data)
{
	int ret;
	struct sgm41548_chip *chip = i2c_get_clientdata(i2c);

#if IS_ENABLED(CONFIG_RT_REGMAP)
	ret = rt_regmap_block_read(chip->m_dev, reg, 1, data);
#else
	ret = sgm41548_read_device(chip->client, reg, 1, data);
#endif /* CONFIG_RT_REGMAP */
	if (ret < 0) {
		dev_err(chip->dev, "%s fail(%d)\n", __func__, ret);
		return ret;
	}
	return 0;
}

static int sgm41548_reg_write(struct i2c_client *i2c, u8 reg, const u8 data)
{
	int ret;
	struct sgm41548_chip *chip = i2c_get_clientdata(i2c);

#if IS_ENABLED(CONFIG_RT_REGMAP)
	ret = rt_regmap_block_write(chip->m_dev, reg, 1, &data);
#else
	ret = sgm41548_write_device(chip->client, reg, 1, &data);
#endif /* CONFIG_RT_REGMAP */
	if (ret < 0)
		dev_err(chip->dev, "%s fail(%d)\n", __func__, ret);
	return ret;
}

static int sgm41548_block_read(struct i2c_client *i2c, u8 reg, int len, void *dst)
{
	int ret;
	struct sgm41548_chip *chip = i2c_get_clientdata(i2c);

#if IS_ENABLED(CONFIG_RT_REGMAP)
	ret = rt_regmap_block_read(chip->m_dev, reg, len, dst);
#else
	ret = sgm41548_read_device(chip->client, reg, len, dst);
#endif /* CONFIG_RT_REGMAP */
	if (ret < 0)
		dev_err(chip->dev, "%s fail(%d)\n", __func__, ret);
	return ret;
}

static int sgm41548_block_write(struct i2c_client *i2c, u8 reg, int len, const void *src)
{
	int ret;
	struct sgm41548_chip *chip = i2c_get_clientdata(i2c);

#if IS_ENABLED(CONFIG_RT_REGMAP)
	ret = rt_regmap_block_write(chip->m_dev, reg, len, src);
#else
	ret = sgm41548_write_device(chip->client, reg, len, src);
#endif /* CONFIG_RT_REGMAP */
	if (ret < 0)
		dev_err(chip->dev, "sgm_pd block write fail\n");
	return ret;
}

static int32_t sgm41548_write_word(struct i2c_client *client, u8 reg_addr, u16 data)
{
	data = cpu_to_le16(data);
	return sgm41548_block_write(client, reg_addr, 2, &data);
}

static int32_t sgm41548_read_word(struct i2c_client *client, u8 reg_addr, u16 *data)
{
	int ret;

	ret = sgm41548_block_read(client, reg_addr, 2, data);
	if (ret < 0)
		return ret;
	*data = le16_to_cpu(*data);
	return 0;
}

static inline int sgm41548_i2c_write8(struct tcpc_device *tcpc, u8 reg, const u8 data)
{
	int ret;
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);

	down(&chip->io_lock);
	ret = sgm41548_reg_write(chip->client, reg, data);
	up(&chip->io_lock);
	return ret;
}

static inline int sgm41548_i2c_write16(struct tcpc_device *tcpc, u8 reg, const u16 data)
{
	int ret;
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);

	down(&chip->io_lock);
	ret = sgm41548_write_word(chip->client, reg, data);
	up(&chip->io_lock);
	return ret;
}

static inline int sgm41548_i2c_read8(struct tcpc_device *tcpc, u8 reg, u8 *data)
{
	int ret;
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);

	down(&chip->io_lock);
	ret = sgm41548_reg_read(chip->client, reg, data);
	up(&chip->io_lock);
	return ret;
}

static inline int sgm41548_i2c_read16(struct tcpc_device *tcpc, u8 reg, u16 *data)
{
	int ret;
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);

	down(&chip->io_lock);
	ret = sgm41548_read_word(chip->client, reg, data);
	up(&chip->io_lock);
	return ret;
}

static inline int sgm41548_i2c_block_read(struct tcpc_device *tcpc, u8 reg,
					int len, void *dst)
{
	int ret;
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);

	down(&chip->io_lock);
	ret = sgm41548_block_read(chip->client, reg, len, dst);
	up(&chip->io_lock);
	return ret;
}

static inline int sgm41548_i2c_block_write(struct tcpc_device *tcpc, u8 reg,
					 int len, const void *src)
{
	int ret;
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);

	down(&chip->io_lock);
	ret = sgm41548_block_write(chip->client, reg, len, src);
	up(&chip->io_lock);
	return ret;
}

static int sgm41548_i2c_update_bits(struct tcpc_device *tcpc, u8 reg, u8 val, u8 mask)
{
	int ret;
	u8 data;
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);

	down(&chip->io_lock);
	ret = sgm41548_reg_read(chip->client, reg, &data);
	if (ret < 0) {
		up(&chip->io_lock);
		return ret;
	}

	data &= ~mask;
	data |= (val & mask);

	ret = sgm41548_reg_write(chip->client, reg, data);
	up(&chip->io_lock);
	return ret;
}

static inline int sgm41548_i2c_set_bit(struct tcpc_device *tcpc, u8 reg, u8 mask)
{
	return sgm41548_i2c_update_bits(tcpc, reg, mask, mask);
}

static inline int sgm41548_i2c_clr_bit(struct tcpc_device *tcpc, u8 reg, u8 mask)
{
	return sgm41548_i2c_update_bits(tcpc, reg, 0x00, mask);
}

#if IS_ENABLED(CONFIG_RT_REGMAP)
static struct rt_regmap_fops sgm41548_regmap_fops = {
	.read_device = sgm41548_read_device,
	.write_device = sgm41548_write_device,
};

static int sgm41548_regmap_init(struct sgm41548_chip *chip)
{
	struct rt_regmap_properties *props;
	char name[32];
	int len;

	props = devm_kzalloc(chip->dev, sizeof(*props), GFP_KERNEL);
	if (!props)
		return -ENOMEM;

	props->register_num = SGM41548_CHIP_REGMAP_SIZE;
	props->rm = sgm41548_chip_regmap;
	props->rt_regmap_mode = RT_MULTI_BYTE | RT_IO_PASS_THROUGH | RT_DBG_SPECIAL;

	len = snprintf(name, sizeof(name), "sgm41548-%02x", chip->client->addr);
	if (len < 0 || len > 32)
		return -EINVAL;
	len = strlen(name);
	props->name = devm_kzalloc(chip->dev, len+1, GFP_KERNEL);
	props->aliases = devm_kzalloc(chip->dev, len+1, GFP_KERNEL);
	if ((!props->name) || (!props->aliases))
		return -ENOMEM;
#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 3, 0)
	strscpy((char *)props->name, name, len + 1);
	strscpy((char *)props->aliases, name, len + 1);
#else
	strlcpy((char *)props->name, name, len + 1);
	strlcpy((char *)props->aliases, name, len + 1);
#endif
	props->io_log_en = 0;
	chip->m_dev = rt_regmap_device_register(props, &sgm41548_regmap_fops, chip->dev, chip->client, chip);
	if (!chip->m_dev) {
		dev_err(chip->dev, "%s register fail\n", __func__);
		return -EINVAL;
	}
	return 0;
}

static void sgm41548_regmap_deinit(struct sgm41548_chip *chip)
{
	rt_regmap_device_unregister(chip->m_dev);
}
#endif /* CONFIG_RT_REGMAP */

static inline int sgm41548_software_reset(struct tcpc_device *tcpc)
{
	int ret;
#if IS_ENABLED(CONFIG_RT_REGMAP)
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);
#endif /* CONFIG_RT_REGMAP */

	ret = sgm41548_i2c_write8(tcpc, SGM41548_REG_RESET_CTRL, SGM41548_SOFT_RESET);
	if (ret < 0)
		return ret;
#if IS_ENABLED(CONFIG_RT_REGMAP)
	rt_regmap_cache_reload(chip->m_dev);
#endif /* CONFIG_RT_REGMAP */
	usleep_range(1000, 2000);

	/* Disable Hard_Reset and Cable_Reset characteristics */
	return sgm41548_i2c_write8(tcpc, SGM41548_REG_RESET_CTRL, 0);
}

static inline int sgm41548_command(struct tcpc_device *tcpc, u8 cmd)
{
	return sgm41548_i2c_write8(tcpc, TCPC_V10_REG_COMMAND, cmd);
}

static inline int sgm41548_init_vendor_mask(struct tcpc_device *tcpc)
{
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);
	u8 sgm_mask = 0;

	sgm_mask |= SGM41548_M_CC_OVP | SGM41548_M_VSAFE0V;

#ifdef CONFIG_TYPEC_CAP_RA_DETACH
	sgm_mask |= SGM41548_M_RA_DETACH;
#endif /* CONFIG_TYPEC_CAP_RA_DETACH */

	return sgm41548_reg_write(chip->client, SGM41548_REG_VENDOR_ALERT_MASK, sgm_mask);
}

static inline int sgm41548_init_alert_mask(struct tcpc_device *tcpc)
{
	u16 mask = TCPC_V10_REG_ALERT_CC_STATUS |
			TCPC_V10_REG_ALERT_POWER_STATUS |
			TCPC_V10_REG_ALERT_FAULT |
			TCPC_V10_REG_ALERT_VENDOR_DEFINED;
	u8 masks[5] = {0x00, 0x00,						 // Alert Mask
				TCPC_V10_REG_POWER_STATUS_VBUS_PRES, // Power Status Mask
				TCPC_V10_REG_FAULT_STATUS_I2C_ERROR, // Fault Status Mask
				0x00}; // Extended Status Mask

	sgm41548_init_vendor_mask(tcpc);

#if IS_ENABLED(CONFIG_USB_POWER_DELIVERY)
	/* Need to handle RX overflow */
	mask |= TCPC_V10_REG_ALERT_TX_SUCCESS |
			TCPC_V10_REG_ALERT_TX_DISCARDED |
			TCPC_V10_REG_ALERT_TX_FAILED |
			TCPC_V10_REG_ALERT_RX_HARD_RST |
			TCPC_V10_REG_ALERT_RX_STATUS |
			TCPC_V10_REG_ALERT_RX_OVERFLOW;
#endif
	*(u16 *)masks = cpu_to_le16(mask);
	return sgm41548_i2c_block_write(tcpc, TCPC_V10_REG_ALERT_MASK, sizeof(masks), masks);
}

static irqreturn_t sgm41548_intr_handler(int irq, void *data)
{
	struct sgm41548_chip *chip = data;
	int ret = 0;

	pm_stay_awake(chip->dev);
	do {
		tcpci_lock_typec(chip->tcpc);
		ret = tcpci_alert(chip->tcpc, false);
		tcpci_unlock_typec(chip->tcpc);
	} while (ret != -ENODATA);
	pm_relax(chip->dev);

	return IRQ_HANDLED;
}

static int sgm41548_init_alert(struct tcpc_device *tcpc)
{
	struct sgm41548_chip *chip = tcpc_get_dev_data(tcpc);
	int ret = 0;
	char *name = NULL;

	/* Mask all alerts and clear them */
	sgm41548_i2c_write16(tcpc, TCPC_V10_REG_ALERT_MASK, 0);
	sgm41548_i2c_write8(tcpc, SGM41548_REG_VENDOR_ALERT_MASK, 0);
	sgm41548_i2c_write16(tcpc, TCPC_V10_REG_ALERT, 0xffff);
	sgm41548_i2c_write8(tcpc, SGM41548_REG_VENDOR_ALERT, 0xff);

	name = devm_kasprintf(chip->dev, GFP_KERNEL, "%s-IRQ", chip->tcpc_desc->name);
	if (!name)
		return -ENOMEM;

	dev_info(chip->dev, "%s name = %s, gpio = %d\n",
				__func__, chip->tcpc_desc->name, chip->irq_gpio);

	ret = devm_gpio_request(chip->dev, chip->irq_gpio, name);
	if (ret < 0) {
		dev_notice(chip->dev, "%s request GPIO fail(%d)\n",
					__func__, ret);
		return ret;
	}

	ret = gpio_direction_input(chip->irq_gpio);
	if (ret < 0) {
		dev_notice(chip->dev, "%s set GPIO fail(%d)\n", __func__, ret);
		return ret;
	}

	ret = gpio_to_irq(chip->irq_gpio);
	if (ret < 0) {
		dev_notice(chip->dev, "%s gpio to irq fail(%d)",
					__func__, ret);
		return ret;
	}
	chip->irq = ret;

	dev_info(chip->dev, "%s IRQ number = %d\n", __func__, chip->irq);

	device_init_wakeup(chip->dev, true);
	ret = devm_request_threaded_irq(chip->dev, chip->irq, NULL,
					sgm41548_intr_handler,
					IRQF_TRIGGER_LOW | IRQF_ONESHOT,
					name, chip);
	if (ret < 0) {
		dev_notice(chip->dev, "%s request irq fail(%d)\n", __func__, ret);
		return ret;
	}
	enable_irq_wake(chip->irq);

	return 0;
}

static inline int sgm41548_vendor_alert_status_clear(struct tcpc_device *tcpc, const u8 *alert)
{
	return sgm41548_i2c_block_write(tcpc, SGM41548_REG_VENDOR_ALERT, 1, alert);
}

static int sgm41548_alert_status_clear(struct tcpc_device *tcpc, u32 mask)
{
	int ret;
	u16 mask_t1;
	u8 mask_t2;

	mask_t1 = mask & 0xffff;
	if (mask_t1) {
		ret = sgm41548_i2c_write16(tcpc, TCPC_V10_REG_ALERT, mask_t1);
		if (ret < 0)
			return ret;
	}

	/* Only clear Vendor INT - vsafe0v here */
	mask_t2 = (mask >> 16) & 0xff;
	if (mask_t2 & SGM41548_INT_VSAFE0V) {
		ret = sgm41548_i2c_write8(tcpc, SGM41548_REG_VENDOR_ALERT, mask_t2 & SGM41548_INT_VSAFE0V);
		if (ret < 0)
			return ret;
	}

	return 0;
}

static int sgm41548_set_clock_gating(struct tcpc_device *tcpc, bool en)
{
	int ret = 0;

#if CONFIG_TCPC_CLOCK_GATING
	int i = 0;

	if (en) {
		SGMPD_INFO("clear all alert\n");
		for (i = 0; i < 2; i++)
			ret = sgm41548_alert_status_clear(tcpc, TCPC_V10_REG_ALERT_RX_ALL_MASK);
	}
#endif	/* CONFIG_TCPC_CLOCK_GATING */

	return 0;
}

static int sgm41548_fault_status_clear(struct tcpc_device *tcpc, u8 status)
{
	return sgm41548_i2c_write8(tcpc, TCPC_V10_REG_FAULT_STATUS, status);
}

static int sgm41548_set_alert_mask(struct tcpc_device *tcpc, u32 mask)
{
	int ret = 0;

	ret = sgm41548_i2c_write16(tcpc, TCPC_V10_REG_ALERT_MASK, mask & 0xffff);
	if (ret < 0)
		return ret;

	return sgm41548_i2c_write8(tcpc, SGM41548_REG_VENDOR_ALERT_MASK, (mask >> 16) & 0xff);
}

static int sgm41548_get_alert_mask(struct tcpc_device *tcpc, u32 *mask)
{
	int ret;
	u16 std_mask;
	u8 vdr_mask;

	ret = sgm41548_i2c_read16(tcpc, TCPC_V10_REG_ALERT_MASK, &std_mask);
	if (ret < 0)
		return ret;
	*mask = std_mask;

	ret = sgm41548_i2c_read8(tcpc, SGM41548_REG_VENDOR_ALERT_MASK, &vdr_mask);
	if (ret < 0)
		return ret;
	*mask |= vdr_mask << 16;

	return 0;
}

__maybe_unused
static int sgm41548_get_alert_status(struct tcpc_device *tcpc, uint32_t *alert)
{
	int ret;
	u16 std_stat;
	u8 vdr_stat;

	ret = sgm41548_i2c_read16(tcpc, TCPC_V10_REG_ALERT, &std_stat);
	if (ret < 0)
		return ret;
	*alert = std_stat;

	ret = sgm41548_i2c_read8(tcpc, SGM41548_REG_VENDOR_ALERT, &vdr_stat);
	if (ret < 0)
		return ret;
	*alert |= vdr_stat << 16;

	return 0;
}

static int sgm41548_get_alert_status_and_mask(struct tcpc_device *tcpc,
							u32 *alert, u32 *mask)
{
	int ret;
	u8 buf[4] = {0};

	ret = sgm41548_i2c_block_read(tcpc, TCPC_V10_REG_ALERT, 4, buf);
	if (ret < 0)
		return ret;
	*alert = le16_to_cpu(*(u16 *)&buf[0]);
	*mask = le16_to_cpu(*(u16 *)&buf[2]);

	ret = sgm41548_i2c_block_read(tcpc, SGM41548_REG_VENDOR_ALERT, 2, buf);
	if (ret < 0)
		return ret;
	*alert |= buf[0] << 16;
	*mask |= buf[1] << 16;

	return 0;
}

static int sgm41548_vbus_change_handler(struct tcpc_device *tcpc)
{
	int ret;
	u8 data;

	ret = sgm41548_i2c_read8(tcpc, TCPC_V10_REG_POWER_STATUS, &data);
	if (ret < 0)
		return ret;
	tcpc->vbus_present = !!(data & TCPC_V10_REG_POWER_STATUS_VBUS_PRES);

	/*
	 * Vsafe0v only triggers when vbus falls under 0.8V,
	 * also update parameter if vbus present triggers
	 */
	ret = sgm41548_i2c_read8(tcpc, SGM41548_REG_VENDOR_STATUS, &data);
	if (ret < 0)
		return ret;
	tcpc->vbus_safe0v = !!(data & SGM41548_VSAFE0V_STATUS);
	return 0;
}

static int sgm41548_get_power_status(struct tcpc_device *tcpc)
{
	return sgm41548_vbus_change_handler(tcpc);
}

static int sgm41548_get_fault_status(struct tcpc_device *tcpc, u8 *status)
{
	return sgm41548_i2c_read8(tcpc, TCPC_V10_REG_FAULT_STATUS, status);
}

static int sgm41548_get_cc(struct tcpc_device *tcpc, int *cc1, int *cc2)
{
	bool act_as_sink = false;
	u8 status = 0, role_ctrl = 0, cc_role = 0;
	int ret = 0;

	ret = sgm41548_i2c_read8(tcpc, TCPC_V10_REG_CC_STATUS, &status);
	if (ret < 0)
		return ret;

	if (status & TCPC_V10_REG_CC_STATUS_DRP_TOGGLING) {
		*cc1 = TYPEC_CC_DRP_TOGGLING;
		*cc2 = TYPEC_CC_DRP_TOGGLING;
		return 0;
	}
	*cc1 = TCPC_V10_REG_CC_STATUS_CC1(status);
	*cc2 = TCPC_V10_REG_CC_STATUS_CC2(status);

	ret = sgm41548_i2c_read8(tcpc, TCPC_V10_REG_ROLE_CTRL, &role_ctrl);
	if (ret < 0)
		return ret;

	if (role_ctrl & TCPC_V10_REG_ROLE_CTRL_DRP)
		act_as_sink = TCPC_V10_REG_CC_STATUS_DRP_RESULT(status);
	else {
		if (tcpc->typec_polarity)
			cc_role = TCPC_V10_REG_CC_STATUS_CC2(role_ctrl);
		else
			cc_role = TCPC_V10_REG_CC_STATUS_CC1(role_ctrl);
		act_as_sink = (cc_role != TYPEC_CC_RP);
	}

	/*
	 * If status is not open, then OR in termination to convert to
	 * enum tcpc_cc_voltage_status.
	 */
	if (*cc1 != TYPEC_CC_VOLT_OPEN)
		*cc1 |= (act_as_sink << 2);
	if (*cc2 != TYPEC_CC_VOLT_OPEN)
		*cc2 |= (act_as_sink << 2);
	return 0;
}

static int sgm41548_set_cc(struct tcpc_device *tcpc, int pull)
{
	int ret = 0;
	u8 data = 0;
	int rp_lvl = TYPEC_CC_PULL_GET_RP_LVL(pull), pull1, pull2;

	SGMPD_INFO("pull=0x%x\n", pull);
	pull = TYPEC_CC_PULL_GET_RES(pull);
	if (pull == TYPEC_CC_DRP) {
		data = TCPC_V10_REG_ROLE_CTRL_RES_SET(0, rp_lvl, TYPEC_CC_RD, TYPEC_CC_RD);
		ret = sgm41548_i2c_write8(tcpc, TCPC_V10_REG_ROLE_CTRL, data);
		if (ret < 0)
			return ret;
		msleep(25);
		data = TCPC_V10_REG_ROLE_CTRL_RES_SET(1, rp_lvl, TYPEC_CC_RP, TYPEC_CC_RP);
		ret = sgm41548_i2c_write8(tcpc, TCPC_V10_REG_ROLE_CTRL, data);
		if (ret < 0)
			return ret;
		ret = sgm41548_command(tcpc, TCPM_CMD_LOOK_CONNECTION);
	} else {
		pull1 = pull2 = pull;

		if (pull == TYPEC_CC_RP &&
			tcpc->typec_state == typec_attached_src) {
			if (tcpc->typec_polarity)
				pull1 = TYPEC_CC_OPEN;
			else
				pull2 = TYPEC_CC_OPEN;
		}
		data = TCPC_V10_REG_ROLE_CTRL_RES_SET(0, rp_lvl, pull1, pull2);
		ret = sgm41548_i2c_write8(tcpc, TCPC_V10_REG_ROLE_CTRL, data);
	}
	return ret;
}

static int sgm41548_set_polarity(struct tcpc_device *tcpc, int polarity)
{
	return (polarity ? sgm41548_i2c_set_bit : sgm41548_i2c_clr_bit)
		(tcpc, TCPC_V10_REG_TCPC_CTRL, TCPC_V10_REG_TCPC_CTRL_PLUG_ORIENT);
}

static int sgm41548_set_vconn(struct tcpc_device *tcpc, int enable)
{
	/* TODO: not support vconn switch yet */
	return 0;
}

static int sgm41548_enable_vsafe0v_detect(struct tcpc_device *tcpc, bool enable)
{
	int ret;

	if (enable) {
		/* Ensure Vendor INT unmasked */
		ret = sgm41548_i2c_set_bit(tcpc, TCPC_V10_REG_ALERT_MASK + 1, BIT(7));
		if (ret)
			return ret;
	}

	return (enable ? sgm41548_i2c_set_bit : sgm41548_i2c_clr_bit)
		(tcpc, SGM41548_REG_VENDOR_ALERT_MASK, SGM41548_M_VSAFE0V);
}

static int sgm41548_set_low_power_mode(struct tcpc_device *tcpc, bool en, int pull)
{
	/* Do not mask vsafe0v int if enter low power */
	if (en)
		return 0;

	return sgm41548_enable_vsafe0v_detect(tcpc, !en);
}

static int sgm41548_tcpc_deinit(struct tcpc_device *tcpc)
{
	return sgm41548_software_reset(tcpc);
}

static int sgm41548_vsafe0v_irq_handler(struct tcpc_device *tcpc)
{
	sgm41548_vbus_change_handler(tcpc);
	return 0;
}

static int sgm41548_cc_ovp_irq_handler(struct tcpc_device *tcpc)
{
	/* TODO */
	return 0;
}

static int sgm41548_tdie_otp_irq_handler(struct tcpc_device *tcpc)
{
	/* TODO */
	return 0;
}

static int sgm41548_ra_detach_irq_handler(struct tcpc_device *tcpc)
{
	/* TODO */
	return 0;
}

struct sgm41548_vendor_alert_handler {
	uint32_t bit_mask;
	int (*handler)(struct tcpc_device *tcpc);
};

#define SGM41548_VENDOR_ALERT_HANDLER(xbit, xhandler) {\
	.bit_mask = 1 << xbit,\
	.handler = xhandler,\
}

static const struct sgm41548_vendor_alert_handler sgm41548_vendor_alert_handlers[] = {
	SGM41548_VENDOR_ALERT_HANDLER(1, sgm41548_vsafe0v_irq_handler),
	SGM41548_VENDOR_ALERT_HANDLER(2, sgm41548_cc_ovp_irq_handler),
	SGM41548_VENDOR_ALERT_HANDLER(4, sgm41548_tdie_otp_irq_handler),
	SGM41548_VENDOR_ALERT_HANDLER(5, sgm41548_ra_detach_irq_handler),
};

static int sgm41548_alert_vendor_defined_handler(struct tcpc_device *tcpc)
{
	int ret, i;
	u8 buf[3];
	u8 *status = &buf[0];
	u8 *alert = &buf[1];
	u8 *mask = &buf[2];

	ret = sgm41548_i2c_block_read(tcpc, SGM41548_REG_VENDOR_STATUS, 3, buf);
	if (ret < 0)
		return ret;

	if (*alert & *mask) {
		SGMPD_INFO("vendor_alert=status,alert,mask(0x%02X,0x%02X,0x%02X)\n",
				*status, *alert, *mask);
		*alert &= *mask;
	}

	sgm41548_vendor_alert_status_clear(tcpc, alert);

	for (i = 0; i < ARRAY_SIZE(sgm41548_vendor_alert_handlers); i++) {
		if (sgm41548_vendor_alert_handlers[i].bit_mask & *alert)
			sgm41548_vendor_alert_handlers[i].handler(tcpc);
	}

	return 0;
}

static int sgm41548_tcpc_init(struct tcpc_device *tcpc, bool sw_reset)
{
	int ret;

	SGMPD_INFO("\n");

	if (sw_reset) {
		ret = sgm41548_software_reset(tcpc);
		if (ret < 0)
			return ret;
	}

	/* UFP Both RD setting */
	/* DRP = 0, RpVal = 0 (Default), Rd, Rd */
	sgm41548_i2c_write8(tcpc, TCPC_V10_REG_ROLE_CTRL,
				TCPC_V10_REG_ROLE_CTRL_RES_SET(0, 0, CC_RD, CC_RD));

	/**
	 * DRP Toggle Cycle : 51.2 + 6.4*val ms
	 * DRP Duty Ctrl : dcSRC / 1024
	 */
	sgm41548_i2c_write8(tcpc, SGM41548_REG_TDRP, 4); // 51.2 + 6.4*4 = 76.8 ms
	sgm41548_i2c_write8(tcpc, SGM41548_REG_DCSRCDRP, TCPC_NORMAL_RP_DUTY * 128 / 1024);

	sgm41548_command(tcpc, TCPM_CMD_ENABLE_VBUS_DETECT);

	/* RX/TX Clock Gating (Auto Mode)*/
	if (!sw_reset)
		sgm41548_set_clock_gating(tcpc, true);

	sgm41548_init_alert_mask(tcpc);

	/**
	 * SHIPPING OFF
	 * It is necessary to wait for at least 6ms after SHUTDOWN_OFF=1.
	 * Because SGM41548 introduces the demmand of delay for power saving.
	 */
	sgm41548_i2c_write8(tcpc, SGM41548_REG_SG_SHUTDOWN, SGM41548_SHUTDOWN_OFF);
	msleep(10);

	return 0;
}

#if IS_ENABLED(CONFIG_USB_POWER_DELIVERY)
static int sgm41548_set_msg_header(struct tcpc_device *tcpc, u8 power_role, u8 data_role)
{
	u8 msg_hdr = TCPC_V10_REG_MSG_HDR_INFO_SET(data_role, power_role);

	return sgm41548_i2c_write8(tcpc, TCPC_V10_REG_MSG_HDR_INFO, msg_hdr);
}

static int sgm41548_set_rx_enable(struct tcpc_device *tcpc, u8 enable)
{
	int ret = 0;

	if (enable)
		ret = sgm41548_set_clock_gating(tcpc, false);

	if (ret == 0)
		ret = sgm41548_i2c_write8(tcpc, TCPC_V10_REG_RX_DETECT, enable);

	if ((ret == 0) && (!enable)) {
		ret = sgm41548_set_clock_gating(tcpc, true);
	}

	return ret;
}

static int sgm41548_get_message(struct tcpc_device *tcpc, u32 *payload,
			u16 *msg_head, enum tcpm_transmit_type *frame_type)
{
	int ret = 0;
	u8 cnt = 0, buf[32];

	ret = sgm41548_i2c_block_read(tcpc, TCPC_V10_REG_RX_BYTE_CNT, 4, buf);
	if (ret < 0)
		return ret;

	cnt = buf[0];
	*frame_type = buf[1];
	*msg_head = le16_to_cpu(*(u16 *)&buf[2]);

	if (cnt <= 3)
		return ret;

	/* Enter BIST mode in advance */
	if ((*msg_head & 0xf01f) == 0x7003 && cnt == 0x1f) {
		sgm41548_i2c_set_bit(tcpc, TCPC_V10_REG_TCPC_CTRL, 
					TCPC_V10_REG_TCPC_CTRL_BIST_TEST_MODE);
	}

	cnt -= 3; /* FRAME_TYPE + HEADER */
	if (cnt > sizeof(buf) - 4)
		cnt = sizeof(buf) - 4;
	ret = sgm41548_i2c_block_read(tcpc, TCPC_V10_REG_RX_DATA, cnt, buf + 4);
	if (ret < 0)
		return ret;
	memcpy(payload, buf + 4, cnt);

	return ret;
}

static int sgm41548_retransmit(struct tcpc_device *tcpc)
{
	return sgm41548_i2c_write8(tcpc, TCPC_V10_REG_TRANSMIT,
				TCPC_V10_REG_TRANSMIT_SET(tcpc->pd_retry_count,
				TCPC_TX_SOP));
}

struct tcpc_transmit_packet {
	u8 cnt;
	u16 msg_header;
	u8 data[sizeof(u32)*7];
} __packed;

static int sgm41548_transmit(struct tcpc_device *tcpc,
					enum tcpm_transmit_type type, u16 header,
					const u32 *data)
{
	int ret, data_cnt;
	struct tcpc_transmit_packet packet;

	if (type < TCPC_TX_HARD_RESET) {
		data_cnt = sizeof(u32) * PD_HEADER_CNT(header);
		packet.cnt = data_cnt + sizeof(u16);
		packet.msg_header = header;
		if (data_cnt > 0)
			memcpy(packet.data, (u8 *)data, data_cnt);

		ret = sgm41548_i2c_block_write(tcpc, TCPC_V10_REG_TX_BYTE_CNT,
							packet.cnt + 1, (u8 *)&packet);
		if (ret < 0)
			return ret;
	}

	return sgm41548_i2c_write8(tcpc, TCPC_V10_REG_TRANSMIT,
						TCPC_V10_REG_TRANSMIT_SET(tcpc->pd_retry_count,
						type));
}

static int sgm41548_set_bist_test_mode(struct tcpc_device *tcpc, bool en)
{
	u8 mask = TCPC_V10_REG_ALERT_CC_STATUS |
			TCPC_V10_REG_ALERT_POWER_STATUS |
			TCPC_V10_REG_ALERT_TX_SUCCESS |
			TCPC_V10_REG_ALERT_TX_DISCARDED |
			TCPC_V10_REG_ALERT_TX_FAILED |
			TCPC_V10_REG_ALERT_RX_HARD_RST |
			TCPC_V10_REG_ALERT_RX_STATUS;

	/* Mask Rx SOP* Alert in BIST Mode and unmask it on exiting */
	if (en) {
		sgm41548_i2c_write8(tcpc, TCPC_V10_REG_ALERT_MASK, mask & ~TCPC_V10_REG_ALERT_RX_STATUS);
	} else {
		/* Clear rx buffer before enabling rx sop* int */
		sgm41548_i2c_write8(tcpc, TCPC_V10_REG_ALERT, TCPC_V10_REG_ALERT_RX_STATUS);
		sgm41548_i2c_write8(tcpc, TCPC_V10_REG_ALERT_MASK, mask);
	}

	return (en ? sgm41548_i2c_set_bit : sgm41548_i2c_clr_bit)
		(tcpc, TCPC_V10_REG_TCPC_CTRL,
		TCPC_V10_REG_TCPC_CTRL_BIST_TEST_MODE);
}
#endif /* CONFIG_USB_POWER_DELIVERY */

static struct tcpc_ops sgm_pd_tcpc_ops = {
	.init = sgm41548_tcpc_init,
	.init_alert_mask = sgm41548_init_alert_mask,
	.alert_status_clear = sgm41548_alert_status_clear,
	.fault_status_clear = sgm41548_fault_status_clear,
	.set_alert_mask = sgm41548_set_alert_mask,
	.get_alert_mask = sgm41548_get_alert_mask,
	.get_alert_status_and_mask = sgm41548_get_alert_status_and_mask,
	.get_power_status = sgm41548_get_power_status,
	.get_fault_status = sgm41548_get_fault_status,
	.get_cc = sgm41548_get_cc,
	.set_cc = sgm41548_set_cc,
	.set_polarity = sgm41548_set_polarity,
	.set_vconn = sgm41548_set_vconn,
	.deinit = sgm41548_tcpc_deinit,
	.alert_vendor_defined_handler = sgm41548_alert_vendor_defined_handler,
	.set_auto_dischg_discnt =  NULL,
	.set_low_power_mode = sgm41548_set_low_power_mode,
#if IS_ENABLED(CONFIG_USB_POWER_DELIVERY)
	.set_msg_header = sgm41548_set_msg_header,
	.set_rx_enable = sgm41548_set_rx_enable,
	.protocol_reset = NULL,
	.get_message = sgm41548_get_message,
	.transmit = sgm41548_transmit,
	.set_bist_test_mode = sgm41548_set_bist_test_mode,
#endif	/* CONFIG_USB_POWER_DELIVERY */
	.retransmit = sgm41548_retransmit,
	.set_cc_hidet = NULL,
	.get_cc_hi = NULL,
#if CONFIG_WATER_DETECTION
	.set_water_protection = NULL,
#endif /* CONFIG_WATER_DETECTION */
	.set_force_discharge = NULL,
};

static int sgm41548_parse_dt(struct sgm41548_chip *chip, struct device *dev)
{
	struct device_node *np = dev->of_node;
	int ret = 0;

	pr_info("%s\n", __func__);

#if !IS_ENABLED(CONFIG_MTK_GPIO) || IS_ENABLED(CONFIG_MTK_GPIOLIB_STAND)
	ret = of_get_named_gpio(np, "sgmpd,intr-gpio", 0);
	if (ret < 0)
		ret = of_get_named_gpio(np, "sgmpd,intr_gpio", 0);

	if (ret < 0) {
		dev_err(dev, "%s no intr_gpio info(gpiolib)\n", __func__);
		return ret;
	}
	chip->irq_gpio = ret;
#else
	ret = of_property_read_u32(np, "sgmpd,intr-gpio-num", &chip->irq_gpio) ?
	      of_property_read_u32(np, "sgmpd,intr_gpio_num", &chip->irq_gpio) : 0;
	if (ret < 0) {
		dev_err(dev, "%s no intr_gpio info\n", __func__);
		return ret;
	}
#endif /* !CONFIG_MTK_GPIO || CONFIG_MTK_GPIOLIB_STAND */
	return ret < 0 ? ret : 0;
}

static int sgm41548_tcpcdev_init(struct sgm41548_chip *chip, struct device *dev)
{
	struct tcpc_desc *desc;
	struct tcpc_device *tcpc = NULL;
	struct device_node *np = dev->of_node;
	u32 val, len;
	const char *name = "default";

	dev_info(dev, "%s\n", __func__);

	desc = devm_kzalloc(dev, sizeof(*desc), GFP_KERNEL);
	if (!desc)
		return -ENOMEM;
	if (of_property_read_u32(np, "sgm-tcpc,role-def", &val) >= 0 ||
		of_property_read_u32(np, "sgm-tcpc,role_def", &val) >= 0) {
		if (val >= TYPEC_ROLE_NR)
			desc->role_def = TYPEC_ROLE_DRP;
		else
			desc->role_def = val;
	} else {
		dev_info(dev, "use default Role DRP\n");
		desc->role_def = TYPEC_ROLE_DRP;
	}

	if (of_property_read_u32(np, "sgm-tcpc,rp-level", &val) >= 0 ||
		of_property_read_u32(np, "sgm-tcpc,rp_level", &val) >= 0) {
		switch (val) {
		case TYPEC_RP_DFT:
		case TYPEC_RP_1_5:
		case TYPEC_RP_3_0:
			desc->rp_lvl = val;
			break;
		default:
			desc->rp_lvl = TYPEC_RP_DFT;
			break;
		}
	}

	dev_info(dev, "sgm41548 default disable vconn\n");
	desc->vconn_supply = TCPC_VCONN_SUPPLY_NEVER;

	if (of_property_read_string(np, "sgm-tcpc,name",
				(const char **)&name) < 0) {
		dev_info(dev, "use default name\n");
	}
	len = strlen(name);
	desc->name = kzalloc(len+1, GFP_KERNEL);
	if (!desc->name)
		return -ENOMEM;
#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 3, 0)
	strscpy((char *)desc->name, name, len + 1);
#else
	strlcpy((char *)desc->name, name, len + 1);
#endif

	chip->tcpc_desc = desc;
	tcpc = tcpc_device_register(dev, desc, &sgm_pd_tcpc_ops, chip);
	if (IS_ERR_OR_NULL(tcpc))
		return -EINVAL;
	chip->tcpc = tcpc;

#if CONFIG_USB_PD_DISABLE_PE
	tcpc->disable_pe = of_property_read_bool(np, "sgm-tcpc,disable-pe") ||
				of_property_read_bool(np, "sgm-tcpc,disable_pe");
#endif	/* CONFIG_USB_PD_DISABLE_PE */

	tcpc->tcpc_flags |= TCPC_FLAGS_RETRY_CRC_DISCARD;
	tcpc->tcpc_flags |= TCPC_FLAGS_ALERT_V10;

#if CONFIG_USB_PD_REV30
	tcpc->tcpc_flags |= TCPC_FLAGS_PD_REV30;
#endif	/* CONFIG_USB_PD_REV30 */
	if (tcpc->tcpc_flags & TCPC_FLAGS_PD_REV30)
		dev_info(dev, "PD_REV30\n");
	else
		dev_info(dev, "PD_REV20\n");

	return 0;
}

static inline int sgm41548_check_revision(struct i2c_client *client)
{
	u16 data = 0;
	int ret = 0;

	ret = i2c_smbus_read_i2c_block_data(client, TCPC_V10_REG_VID, 2,
						(u8 *)&data);
	if (ret < 0) {
		dev_notice(&client->dev, "read Vendor ID fail(%d)\n", ret);
		return ret;
	}
	data = le16_to_cpu(data);
	if (data != SGM41548_VID) {
		dev_info(&client->dev, "%s failed, VID=0x%04x\n",
					__func__, data);
		return -ENODEV;
	}

	ret = i2c_smbus_read_i2c_block_data(client, TCPC_V10_REG_PID, 2,
						(u8 *)&data);
	if (ret < 0) {
		dev_notice(&client->dev, "read Product ID fail(%d)\n", ret);
		return ret;
	}
	data = le16_to_cpu(data);
	if (data != SGM41548_PID) {
		dev_info(&client->dev, "%s failed, PID=0x%04x\n",
					__func__, data);
		return -ENODEV;
	}

	ret = i2c_smbus_read_i2c_block_data(client, TCPC_V10_REG_DID, 2,
					    (u8 *)&data);
	if (ret < 0) {
		dev_notice(&client->dev, "read Device ID fail(%d)\n", ret);
		return ret;
	}
	return le16_to_cpu(data);
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 3, 0)
static int sgm41548_tcpc_probe(struct i2c_client *client)
#else
static int sgm41548_tcpc_probe(struct i2c_client *client, const struct i2c_device_id *id)
#endif
{
	struct sgm41548_chip *chip;
	int ret = 0, chip_id;
	bool use_dt = client->dev.of_node;

	pr_info("%s (%s)\n", __func__, SGM41548_DRV_VERSION);
	ret = i2c_check_functionality(client->adapter,
						I2C_FUNC_SMBUS_I2C_BLOCK |
						I2C_FUNC_SMBUS_BYTE_DATA);
	pr_info("%s I2C functionality : %s\n", __func__, ret ? "ok" : "fail");

	chip_id = sgm41548_check_revision(client);
	if (chip_id < 0)
		return chip_id;

	chip = devm_kzalloc(&client->dev, sizeof(*chip), GFP_KERNEL);
	if (!chip)
		return -ENOMEM;

	if (use_dt) {
		ret = sgm41548_parse_dt(chip, &client->dev);
		if (ret < 0)
			return ret;
	} else {
		dev_err(&client->dev, "no dts node\n");
		return -ENODEV;
	}
	chip->chip_id = chip_id;
	chip->dev = &client->dev;
	chip->client = client;
	sema_init(&chip->io_lock, 1);
	i2c_set_clientdata(client, chip);
	dev_info(chip->dev, "sgm_pd_chipID = 0x%0x\n", chip_id);

#if IS_ENABLED(CONFIG_RT_REGMAP)
	ret = sgm41548_regmap_init(chip);
	if (ret < 0) {
		dev_err(chip->dev, "sgm_pd regmap init fail\n");
		goto err_regmap_init;
	}
#endif /* CONFIG_RT_REGMAP */

	ret = sgm41548_tcpcdev_init(chip, chip->dev);
	if (ret < 0) {
		dev_notice(chip->dev, "sgm_pd tcpc dev init fail\n");
		goto err_tcpc_reg;
	}

	ret = sgm41548_software_reset(chip->tcpc);
	if (ret < 0) {
		dev_err(chip->dev, "%s sw reset fail\n", __func__);
		goto err_sw_reset;
	}

	ret = sgm41548_init_alert(chip->tcpc);
	if (ret < 0) {
		pr_err("sgm_pd init alert fail\n");
		goto err_irq_init;
	}

	dev_info(chip->dev, "%s successfully!\n", __func__);
	return 0;

err_irq_init:
err_sw_reset:
	tcpc_device_unregister(chip->dev, chip->tcpc);
err_tcpc_reg:
#if IS_ENABLED(CONFIG_RT_REGMAP)
	sgm41548_regmap_deinit(chip);
err_regmap_init:
#endif /* CONFIG_RT_REGMAP */
	return ret;
}

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 1, 0)
static void sgm41548_tcpc_remove(struct i2c_client *client)
{
	struct sgm41548_chip *chip = i2c_get_clientdata(client);

	disable_irq(chip->irq);
	tcpc_device_unregister(chip->dev, chip->tcpc);
#if IS_ENABLED(CONFIG_RT_REGMAP)
	sgm41548_regmap_deinit(chip);
#endif /* CONFIG_RT_REGMAP */
}
#else
static int sgm41548_tcpc_remove(struct i2c_client *client)
{
	struct sgm41548_chip *chip = i2c_get_clientdata(client);

	disable_irq(chip->irq);
	tcpc_device_unregister(chip->dev, chip->tcpc);
#if IS_ENABLED(CONFIG_RT_REGMAP)
	sgm41548_regmap_deinit(chip);
#endif /* CONFIG_RT_REGMAP */

	return 0;
}
#endif

static void sgm41548_tcpc_shutdown(struct i2c_client *client)
{
	struct sgm41548_chip *chip = i2c_get_clientdata(client);

	disable_irq(chip->irq);
	tcpm_shutdown(chip->tcpc);

	/* For power saving */
	sgm41548_i2c_write8(chip->tcpc, SGM41548_REG_SG_SHUTDOWN, SGM41548_SHUTDOWN_OFF);
	msleep(10);
	sgm41548_i2c_write8(chip->tcpc, TCPC_V10_REG_ROLE_CTRL,
						TCPC_V10_REG_ROLE_CTRL_RES_SET(0, 0, CC_RD, CC_RD));
	sgm41548_i2c_write8(chip->tcpc, SGM41548_REG_SG_SHUTDOWN, 0);
}

static int __maybe_unused sgm41548_tcpc_suspend(struct device *dev)
{
	struct sgm41548_chip *chip = dev_get_drvdata(dev);

	dev_info(dev, "%s irq_gpio = %d\n",
		      __func__, gpio_get_value(chip->irq_gpio));

	return tcpm_suspend(chip->tcpc);
}

static int __maybe_unused sgm41548_tcpc_resume(struct device *dev)
{
	struct sgm41548_chip *chip = dev_get_drvdata(dev);

	dev_info(dev, "%s irq_gpio = %d\n",
		      __func__, gpio_get_value(chip->irq_gpio));

	tcpm_resume(chip->tcpc);
	return 0;
}

static const struct dev_pm_ops sgm41548_tcpc_pm_ops = {
	SET_SYSTEM_SLEEP_PM_OPS(sgm41548_tcpc_suspend, sgm41548_tcpc_resume)
};

static const struct of_device_id sgm41548_tcpc_of_match_table[] = {
	{.compatible = "sgm,sgm41548_typec",},
	{},
};
MODULE_DEVICE_TABLE(of, sgm41548_tcpc_of_match_table);

static struct i2c_driver sgm41548_tcpc_driver = {
	.probe = sgm41548_tcpc_probe,
	.remove = sgm41548_tcpc_remove,
	.shutdown = sgm41548_tcpc_shutdown,
	.driver = {
		.name = "sgm41548_typec",
		.owner = THIS_MODULE,
		.of_match_table = sgm41548_tcpc_of_match_table,
		.pm = &sgm41548_tcpc_pm_ops,
	},
};

static int __init sgm41548_init(void)
{
	struct device_node *np;

	pr_info("%s (%s)\n", __func__, SGM41548_DRV_VERSION);
	np = of_find_node_by_name(NULL, "sgm41548_typec");
	pr_info("%s sgm_pd node %s\n", __func__,
		np == NULL ? "not found" : "found");

	return i2c_add_driver(&sgm41548_tcpc_driver);
}
subsys_initcall(sgm41548_init);

static void __exit sgm41548_exit(void)
{
	i2c_del_driver(&sgm41548_tcpc_driver);
}
module_exit(sgm41548_exit);

MODULE_DESCRIPTION("SGM41548 TCPC Driver");
MODULE_VERSION(SGM41548_DRV_VERSION);
MODULE_LICENSE("GPL");

/**** Release Note ****
 * 2.0.12_MTK
 *	(1) Do I2C/IO transactions when system resumed
 *	(2) Reduce log printing
 *	(3) Control CC Open in the deinit ops
 *	(4) Decrease BMC Decoder idle time to 17.982us
 *
 * 2.0.11_MTK
 *	(1) Decrease the I2C/IO transactions
 *	(2) Remove the old way of get_power_status()
 *	(3) Add CONFIG_TYPEC_SNK_ONLY_WHEN_SUSPEND
 *
 * 2.0.10_MTK
 *	(1) Add cc_hi ops
 *	(2) Revise WD and CTD flows
 *
 * 2.0.9_MTK
 * (1) Do I2C/IO transactions when system resumed
 * (2) Reduce log printing
 * (3) Control CC Open in the deinit ops
 *
 * 2.0.8_MTK
 * (1) Decrease the I2C/IO transactions
 * (2) Remove the old way of get_power_status()
 * (3) Add CONFIG_TYPEC_SNK_ONLY_WHEN_SUSPEND
 *
 * 2.0.7_MTK
 * (1) Revise suspend/resume flow for IRQ
 * (2) Revise auto idle mode
 *
 * 2.0.6_MTK
 * (1) Revert Vconn OC to shutdown mode
 * (2) Revise IRQ handling
 *
 * 2.0.5_MTK
 * (1) Utilize rt-regmap to reduce I2C accesses
 * (2) Decrease VBUS present threshold (VBUS_CAL) by 60mV (2LSBs)
 *
 * 2.0.4_MTK
 * (1) Mask vSafe0V IRQ before entering low power mode
 * (2) Disable auto idle mode before entering low power mode
 * (3) Reset Protocol FSM and clear RX alerts twice before clock gating
 *
 * 2.0.3_MTK
 * (1) Single Rp as Attatched.SRC for Ellisys TD.4.9.4
 *
 * 2.0.2_MTK
 * (1) Replace wake_lock with wakeup_source
 * (2) Move down the shipping off
 * (3) Add support for NoRp.SRC
 * (4) Reg0x71[7] = 1'b1 to workaround unstable VDD Iq in low power mode
 * (5) Add get_alert_mask of tcpc_ops
 *
 * 2.0.1_MTK
 * First released PD3.0 Driver on MTK platform
 */
