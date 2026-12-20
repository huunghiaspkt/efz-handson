/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * LED brightness page.
 */

#include "lcd/lcd_page.h"
#include "lcd/lcd_show.h"

void light_start(void);
void light_stop(void);

#define YELLOW	0xFFC940

static lv_obj_t *value;
static lv_obj_t *bar;

static void create(lv_obj_t *p)
{
	lcd_label(p, &lv_font_montserrat_10, LCD_COLOR_MUTED, 6, 4, "LED1 + LED2");
	value = lcd_label(p, &lv_font_montserrat_24, LCD_COLOR_TEXT, 6, 20, "");

	bar = lv_bar_create(p);
	lv_obj_set_size(bar, LCD_PAGE_W - 12, 10);
	lv_obj_set_pos(bar, 6, 56);
	lv_obj_set_style_bg_color(bar, lv_color_hex(LCD_COLOR_SURFACE), LV_PART_MAIN);
	lv_obj_set_style_bg_color(bar, lv_color_hex(YELLOW), LV_PART_INDICATOR);

	lcd_label(p, &lv_font_montserrat_10, LCD_COLOR_MUTED, 6, 76, "BN1 brighter\nBN2 dimmer");
}

static void on_msg(const struct zbus_channel *chan, const void *msg)
{
	int percent = *(const int *)msg;

	if (chan != &lcd_light_chan) {
		return;
	}
	lv_label_set_text_fmt(value, "%d %%", percent);
	lv_bar_set_value(bar, percent, LV_ANIM_OFF);
}

LCD_APP_DEFINE(light_page, 4, "Light", YELLOW, create, on_msg, light_start, light_stop);
