/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Light app: LED1 and LED2 brightness with PWM, while the Light page is shown.
 *   BN1: brighter      BN2: dimmer
 */

#include <math.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>

#include "lcd/lcd_show.h"

LOG_MODULE_REGISTER(light, CONFIG_APP_LOG_LEVEL);

#define LEDC	DT_NODELABEL(ledc0)
#define STEP	10

/* LEDC's pin setup, to take the LED pins back from other apps */
PINCTRL_DT_DEV_CONFIG_DECLARE(LEDC);

static const struct pwm_dt_spec leds[] = {
	PWM_DT_SPEC_GET(DT_NODELABEL(pwm_led1)),
	PWM_DT_SPEC_GET(DT_NODELABEL(pwm_led2)),
};

K_MUTEX_DEFINE(light_lock);
static bool active;
static int level = 30;

static void set_pulse(uint32_t pulse)
{
	for (size_t i = 0; i < ARRAY_SIZE(leds); i++) {
		pwm_set_pulse_dt(&leds[i], pulse);
	}
}

static void set_level(int percent)
{
	/* Eyes see brightness on a curve: 50 % duty looks almost full on */
	set_pulse((uint32_t)(leds[0].period * powf(percent / 100.0f, 2.2f)));
	level = percent;
	lcd_show_light(level);
	LOG_INF("brightness %d %%", level);
}

static void on_key(struct input_event *evt, void *user_data)
{
	if (evt->type != INPUT_EV_KEY || !evt->value) {
		return;
	}

	k_mutex_lock(&light_lock, K_FOREVER);
	if (active && evt->code == INPUT_KEY_0) {		/* BN1 */
		set_level(MIN(level + STEP, 100));
	} else if (active && evt->code == INPUT_KEY_1) {	/* BN2 */
		set_level(MAX(level - STEP, 0));
	}
	k_mutex_unlock(&light_lock);
}
INPUT_CALLBACK_DEFINE(NULL, on_key, NULL);

void light_start(void)
{
	k_mutex_lock(&light_lock, K_FOREVER);
	if (pwm_is_ready_dt(&leds[0]) &&
	    pinctrl_apply_state(PINCTRL_DT_DEV_CONFIG_GET(LEDC), PINCTRL_STATE_DEFAULT) == 0) {
		set_level(level);
		active = true;
	} else {
		LOG_ERR("PWM not ready");
	}
	k_mutex_unlock(&light_lock);
}

void light_stop(void)
{
	k_mutex_lock(&light_lock, K_FOREVER);
	active = false;
	set_pulse(0);
	k_mutex_unlock(&light_lock);
}
