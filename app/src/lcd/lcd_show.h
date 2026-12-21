/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Show data on the LCD. Safe from any thread or ISR.
 */

#ifndef APP_LCD_SHOW_H_
#define APP_LCD_SHOW_H_

#include <stdbool.h>
#include <zephyr/zbus/zbus.h>

struct lcd_accel_msg {
	float x;
	float y;
	float z;
};

struct lcd_io_msg {
	int idx;
	bool on;
};

#define LCD_NAME_LEN	32
#define LCD_FILES_MAX	32
#define LCD_TEXT_LEN	128

/* A folder: names end with '/' for sub-folders */
struct lcd_files_msg {
	char title[LCD_NAME_LEN];
	char names[LCD_FILES_MAX][LCD_NAME_LEN];
	uint8_t count;
	uint8_t selected;
};

/* A short message */
struct lcd_text_msg {
	char title[LCD_NAME_LEN];
	char text[LCD_TEXT_LEN];
};

ZBUS_CHAN_DECLARE(lcd_temperature_chan, lcd_humidity_chan, lcd_accel_chan,
		  lcd_button_chan, lcd_led_chan, lcd_files_chan, lcd_text_chan);
ZBUS_CHAN_DECLARE(lcd_light_chan);

void lcd_show_temperature(float celsius);
void lcd_show_humidity(float percent);
void lcd_show_accel(float x, float y, float z);	/* m/s^2 */
void lcd_show_button(int idx, bool pressed);	/* 0 BN1, 1 BN2, 2 BOOT */
void lcd_show_led(int idx, bool on);		/* 0 LED1, 1 LED2 */
void lcd_show_files(const struct lcd_files_msg *files);
void lcd_show_text(const struct lcd_text_msg *text);
void lcd_show_light(int percent);		/* 0..100 */

#endif /* APP_LCD_SHOW_H_ */
