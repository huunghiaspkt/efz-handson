/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * I/O app: LED1 blinks, LED2 follows BN1, while the I/O page is shown.
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>

#include "lcd/lcd_show.h"
#include "modules/sd/sd.h"

LOG_MODULE_REGISTER(io, CONFIG_APP_LOG_LEVEL);

static const struct gpio_dt_spec led1 = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const struct gpio_dt_spec led2 = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);

K_MUTEX_DEFINE(io_lock);
static bool active;

static void led_set(const struct gpio_dt_spec *led, int idx, bool on)
{
	k_mutex_lock(&io_lock, K_FOREVER);
	if (active) {
		gpio_pin_set_dt(led, on);
		lcd_show_led(idx, on);
	}
	k_mutex_unlock(&io_lock);
}

void io_start(void)
{
	k_mutex_lock(&io_lock, K_FOREVER);
	gpio_pin_configure_dt(&led1, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&led2, GPIO_OUTPUT_INACTIVE);
	active = true;
	k_mutex_unlock(&io_lock);
}

void io_stop(void)
{
	k_mutex_lock(&io_lock, K_FOREVER);
	gpio_pin_set_dt(&led1, 0);
	gpio_pin_set_dt(&led2, 0);
	lcd_show_led(0, false);
	lcd_show_led(1, false);
	active = false;
	k_mutex_unlock(&io_lock);
}

static void on_key(struct input_event *evt, void *user_data)
{
	if (evt->type != INPUT_EV_KEY) {
		return;
	}

	switch (evt->code) {
	case INPUT_KEY_0:		/* BN1 */
		LOG_INF("BN1 %s", evt->value ? "pressed" : "released");
		lcd_show_button(0, evt->value);
		if (!(IS_ENABLED(CONFIG_APP_SD_READER) && sd_reader_active())) {
			led_set(&led2, 1, evt->value);
		}
		break;
	case INPUT_KEY_1:		/* BN2 */
		LOG_INF("BN2 %s", evt->value ? "pressed" : "released");
		lcd_show_button(1, evt->value);
		break;
	default:
		break;
	}
}
INPUT_CALLBACK_DEFINE(NULL, on_key, NULL);

static void io_thread(void *p1, void *p2, void *p3)
{
	bool on = false;

	while (true) {
		k_msleep(500);
		if (IS_ENABLED(CONFIG_APP_SD_READER) && sd_reader_active()) {
			continue;
		}
		on = !on;
		led_set(&led1, 0, on);
	}
}

K_THREAD_DEFINE(io_tid, 1024, io_thread, NULL, NULL, NULL, 8, 0, 0);
