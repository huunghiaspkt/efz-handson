/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * microSD page: a folder's list, or a message.
 */

#include "lcd/lcd_page.h"
#include "lcd/lcd_show.h"
#include "sd.h"

#define BLUE		0x38BDF8
#define ROW_H		16
#define TOP		22
#define ROWS		((LCD_PAGE_H - TOP) / ROW_H)

static lv_obj_t *where;
static lv_obj_t *list;
static lv_obj_t *cursor;
static lv_obj_t *rows[ROWS];
static lv_obj_t *message;

static void show_files(const struct lcd_files_msg *m)
{
	/* Scroll so the selected row stays on screen */
	int first = m->selected >= ROWS ? m->selected - ROWS + 1 : 0;

	lv_label_set_text(where, m->title);
	for (int i = 0; i < ROWS; i++) {
		int n = first + i;

		lv_label_set_text(rows[i], n < m->count ? m->names[n] : "");
		lv_obj_set_style_text_color(rows[i], lv_color_hex(n == m->selected ?
					    LCD_COLOR_BG : LCD_COLOR_TEXT), 0);
	}
	lv_obj_set_hidden(cursor, m->count == 0);
	lv_obj_set_y(cursor, TOP + (m->selected - first) * ROW_H);
	if (m->count == 0) {
		lv_label_set_text(rows[0], "(empty)");
	}
	lv_obj_set_hidden(message, true);
	lv_obj_set_hidden(list, false);
}

static void show_text(const struct lcd_text_msg *m)
{
	lv_label_set_text(where, m->title);
	lv_label_set_text(message, m->text);
	lv_obj_set_hidden(list, true);
	lv_obj_set_hidden(message, false);
}

static void create(lv_obj_t *p)
{
	where = lcd_label(p, &lv_font_montserrat_12, BLUE, 6, 2, "/");
	/* One line: a long name ends in "..." instead of wrapping */
	lv_obj_set_size(where, LCD_PAGE_W - 12, ROW_H);
	lv_label_set_long_mode(where, LV_LABEL_LONG_MODE_DOTS);

	list = lv_obj_create(p);
	lv_obj_remove_style_all(list);
	lv_obj_set_size(list, LCD_PAGE_W, LCD_PAGE_H);

	cursor = lv_obj_create(list);
	lv_obj_remove_style_all(cursor);
	lv_obj_set_size(cursor, LCD_PAGE_W - 4, ROW_H);
	lv_obj_set_x(cursor, 2);
	lv_obj_set_style_radius(cursor, 3, 0);
	lv_obj_set_style_bg_color(cursor, lv_color_hex(BLUE), 0);
	lv_obj_set_style_bg_opa(cursor, LV_OPA_COVER, 0);
	lv_obj_set_hidden(cursor, true);

	for (int i = 0; i < ROWS; i++) {
		rows[i] = lcd_label(list, &lv_font_montserrat_12, LCD_COLOR_TEXT, 6,
				    TOP + i * ROW_H + 1, "");
		lv_obj_set_size(rows[i], LCD_PAGE_W - 12, ROW_H - 2);
		lv_label_set_long_mode(rows[i], LV_LABEL_LONG_MODE_DOTS);
	}

	message = lcd_label(p, &lv_font_montserrat_12, LCD_COLOR_TEXT, 6, TOP + 4, "");
	lv_obj_set_width(message, LCD_PAGE_W - 12);
	lv_label_set_long_mode(message, LV_LABEL_LONG_MODE_WRAP);
	lv_obj_set_hidden(message, true);
}

static void on_msg(const struct zbus_channel *chan, const void *msg)
{
	if (chan == &lcd_files_chan) {
		show_files(msg);
	} else if (chan == &lcd_text_chan) {
		show_text(msg);
	}
}

LCD_APP_DEFINE(sd_page, 2, "microSD", BLUE, create, on_msg, sd_app_start, sd_app_stop);
