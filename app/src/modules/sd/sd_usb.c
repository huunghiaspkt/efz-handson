/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * USB console (CDC ACM) and the microSD card as a USB drive.
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/disk.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/usb/usbd.h>
#include <zephyr/usb/class/usbd_msc.h>
#include <zephyr/logging/log.h>

#include "sd.h"

LOG_MODULE_REGISTER(card_usb, CONFIG_APP_LOG_LEVEL);

/* Zephyr sample VID/PID */
USBD_DEVICE_DEFINE(efz_usbd, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)), 0x2fe3, 0x0008);

USBD_DESC_LANG_DEFINE(efz_lang);
USBD_DESC_MANUFACTURER_DEFINE(efz_mfr, "EmbeddedFun");
USBD_DESC_PRODUCT_DEFINE(efz_product, "EFZ-ESP32S3");
USBD_DESC_CONFIG_DEFINE(efz_cfg_desc, "Console and card reader");
USBD_CONFIGURATION_DEFINE(efz_cfg, 0, 125, &efz_cfg_desc);

/* Card disk from devicetree */
USBD_DEFINE_MSC_LUN(sd, "SDR", "EFZ", "microSD", "1.00");

/* "SDR" wraps "SD" for the host: LED1 on reads, LED2 on writes */
static const struct gpio_dt_spec led_read = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec led_write = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static bool reader_on;
static atomic_t leds_owned;

static void leds_off(struct k_work *work)
{
	gpio_pin_set_dt(&led_read, 0);
	gpio_pin_set_dt(&led_write, 0);
}
static K_WORK_DELAYABLE_DEFINE(leds_off_work, leds_off);

void sd_usb_leds(bool take)
{
	if (take) {
		gpio_pin_configure_dt(&led_read, GPIO_OUTPUT_INACTIVE);
		gpio_pin_configure_dt(&led_write, GPIO_OUTPUT_INACTIVE);
		atomic_set(&leds_owned, 1);
	} else {
		atomic_set(&leds_owned, 0);
		k_work_cancel_delayable(&leds_off_work);
		leds_off(NULL);
	}
}

static void blink(const struct gpio_dt_spec *led)
{
	if (!atomic_get(&leds_owned)) {
		return;
	}
	gpio_pin_set_dt(led, 1);
	k_work_reschedule(&leds_off_work, K_MSEC(30));
}

static int sdr_init(struct disk_info *disk)
{
	return disk_access_init("SD");
}

static int sdr_status(struct disk_info *disk)
{
	if (!reader_on) {
		return DISK_STATUS_NOMEDIA;	/* board owns the card */
	}
	return disk_access_status("SD");
}

static int sdr_read(struct disk_info *disk, uint8_t *buf, uint32_t sector, uint32_t count)
{
	if (!reader_on) {
		return -EIO;
	}
	blink(&led_read);
	return disk_access_read("SD", buf, sector, count);
}

static int sdr_write(struct disk_info *disk, const uint8_t *buf, uint32_t sector, uint32_t count)
{
	if (!reader_on) {
		return -EIO;
	}
	blink(&led_write);
	return disk_access_write("SD", buf, sector, count);
}

static int sdr_ioctl(struct disk_info *disk, uint8_t cmd, void *buf)
{
	if (!reader_on) {
		return -EIO;	/* board owns the card */
	}
	return disk_access_ioctl("SD", cmd, buf);
}

static const struct disk_operations sdr_ops = {
	.init = sdr_init,
	.status = sdr_status,
	.read = sdr_read,
	.write = sdr_write,
	.ioctl = sdr_ioctl,
};

static struct disk_info sdr_disk = {
	.name = "SDR",
	.ops = &sdr_ops,
};

bool sd_reader_active(void)
{
	return reader_on;
}

int sd_usb_start(void)
{
	int err;

	disk_access_register(&sdr_disk);
	usbd_add_descriptor(&efz_usbd, &efz_lang);
	usbd_add_descriptor(&efz_usbd, &efz_mfr);
	usbd_add_descriptor(&efz_usbd, &efz_product);

	err = usbd_add_configuration(&efz_usbd, USBD_SPEED_FS, &efz_cfg);
	if (!err) {
		/* IAD: CDC ACM uses two interfaces */
		usbd_device_set_code_triple(&efz_usbd, USBD_SPEED_FS, USB_BCC_MISCELLANEOUS,
					    0x02, 0x01);
		err = usbd_register_all_classes(&efz_usbd, USBD_SPEED_FS, 1, NULL);
	}
	if (!err) {
		err = usbd_init(&efz_usbd);
	}
	if (!err) {
		err = usbd_enable(&efz_usbd);
	}
	if (err) {
		LOG_ERR("USB start: %d", err);
	}
	return err;
}

void sd_reader_set(bool on)
{
	if (on) {
		/* After a host eject MSC reports no medium until a bus reset */
		usbd_disable(&efz_usbd);
		reader_on = true;
		usbd_enable(&efz_usbd);
	} else {
		reader_on = false;
	}
}
