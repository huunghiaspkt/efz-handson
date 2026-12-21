/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Browse the microSD card's folders and files on the LCD.
 *   BN1: next      BN2: previous      double press: open (".." goes up)
 *   hold BN1: card reader on/off
 */

#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>
#include <zephyr/input/input.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/logging/log.h>
#include <ff.h>

#include "lcd/lcd_show.h"
#include "sd.h"

LOG_MODULE_REGISTER(card, CONFIG_APP_LOG_LEVEL);

#define MOUNT_POINT	"/SD:"
#define HOLD_MS		600

enum key { KEY_NEXT, KEY_PREV, KEY_OPEN, KEY_READER };

K_MSGQ_DEFINE(key_q, sizeof(enum key), 8, 4);

static FATFS fat;
static struct fs_mount_t mnt = {
	.type = FS_FATFS,
	.fs_data = &fat,
	.mnt_point = MOUNT_POINT,
};

static char path[128] = MOUNT_POINT;
static struct lcd_files_msg files;
static struct lcd_text_msg text;
static bool mounted;
static char format[LCD_NAME_LEN];
static bool reader;
static bool card_in;
static atomic_t active;

#define NO_CARD "No card.\n\nInsert a FAT32 or\nexFAT card."

static void on_key(struct input_event *evt, void *user_data)
{
	static int64_t bn1_down;
	enum key key;

	if (evt->type != INPUT_EV_KEY || !atomic_get(&active)) {
		return;
	}

	switch (evt->code) {
	case INPUT_KEY_0:	/* raw BN1, for the hold */
		if (evt->value) {
			bn1_down = k_uptime_get();
			return;
		}
		if (k_uptime_get() - bn1_down < HOLD_MS) {
			return;
		}
		key = KEY_READER;
		break;
	case INPUT_KEY_DOWN:	/* from double-tap */
		key = KEY_NEXT;
		break;
	case INPUT_KEY_UP:
		key = KEY_PREV;
		break;
	case INPUT_KEY_ENTER:
		key = KEY_OPEN;
		break;
	default:
		return;
	}
	if (evt->value || key == KEY_READER) {
		k_msgq_put(&key_q, &key, K_NO_WAIT);
	}
}
INPUT_CALLBACK_DEFINE(NULL, on_key, NULL);

void sd_app_start(void)
{
	if (IS_ENABLED(CONFIG_APP_SD_READER)) {
		sd_usb_leds(true);
	}
	atomic_set(&active, 1);
}

void sd_app_stop(void)
{
	atomic_set(&active, 0);
	if (IS_ENABLED(CONFIG_APP_SD_READER)) {
		sd_usb_leds(false);
	}
}

static void show_message(const char *title, const char *body)
{
	strncpy(text.title, title, sizeof(text.title) - 1);
	strncpy(text.text, body, sizeof(text.text) - 1);
	lcd_show_text(&text);
}

static int list_folder(void)
{
	struct fs_dir_t dir;
	struct fs_dirent entry;
	const char *title;
	int err;

	fs_dir_t_init(&dir);
	err = fs_opendir(&dir, path);
	if (err) {
		LOG_ERR("open %s: %d", path, err);
		return err;
	}

	files.count = 0;
	files.selected = 0;
	if (path[strlen(MOUNT_POINT)] != '\0') {
		strcpy(files.names[files.count++], "..");
	}
	while (files.count < LCD_FILES_MAX && fs_readdir(&dir, &entry) == 0 &&
	       entry.name[0] != '\0') {
		/* short name for the LCD */
		snprintk(files.names[files.count++], LCD_NAME_LEN, "%.*s%s", LCD_NAME_LEN - 2,
			 entry.name, entry.type == FS_DIR_ENTRY_DIR ? "/" : "");
	}
	fs_closedir(&dir);

	/* title: last path part, or the format at the root */
	title = path[strlen(MOUNT_POINT)] ? &path[strlen(MOUNT_POINT)] : format;
	title += MAX(0, (int)strlen(title) - (LCD_NAME_LEN - 1));
	strncpy(files.title, title, sizeof(files.title) - 1);
	LOG_INF("%s (%u entries)", path, files.count);
	lcd_show_files(&files);
	return 0;
}

/* full name of entry n */
static int entry_at(int n, struct fs_dirent *entry)
{
	struct fs_dir_t dir;
	int err;

	if (strcmp(files.names[0], "..") == 0) {
		n--;	/* ".." is not on the card */
	}

	fs_dir_t_init(&dir);
	err = fs_opendir(&dir, path);
	while (err == 0 && n-- >= 0) {
		err = fs_readdir(&dir, entry);
		if (err == 0 && entry->name[0] == '\0') {
			err = -ENOENT;
		}
	}
	fs_closedir(&dir);
	return err;
}

static void go_back(void)
{
	if (strlen(path) > strlen(MOUNT_POINT)) {
		*strrchr(path, '/') = '\0';
		list_folder();
	}
}

static void open_selected(void)
{
	static struct fs_dirent entry;
	size_t end = strlen(path);

	if (files.count == 0) {
		return;
	}
	if (strcmp(files.names[files.selected], "..") == 0) {
		go_back();
		return;
	}
	if (entry_at(files.selected, &entry) != 0) {
		return;
	}
	if (entry.type == FS_DIR_ENTRY_FILE) {
		return;
	}
	if (end + 1 + strlen(entry.name) >= sizeof(path)) {
		LOG_WRN("path too long");
		return;
	}
	path[end] = '/';
	strcpy(&path[end + 1], entry.name);
	if (list_folder() != 0) {
		path[end] = '\0';
	}
}

static int mount_card(void)
{
	int err = fs_mount(&mnt);

	if (err) {
		LOG_WRN("no card (%d)", err);
		show_message("microSD", NO_CARD);
		return err;
	}
	mounted = true;
	strcpy(path, MOUNT_POINT);

	snprintk(format, sizeof(format), "/  %s",
		 fat.fs_type == FS_EXFAT ? "exFAT" : fat.fs_type == FS_FAT32 ? "FAT32" :
		 fat.fs_type == FS_FAT16 ? "FAT16" : "FAT12");
	LOG_INF("card mounted, %s", &format[3]);
	return list_folder();
}

static void toggle_reader(void)
{
	if (!IS_ENABLED(CONFIG_APP_SD_READER)) {
		return;
	}
	if (!reader) {
		/* only one side may use the card */
		if (mounted) {
			fs_unmount(&mnt);
			mounted = false;
		}
		/* fs_unmount() powers the card down */
		disk_access_ioctl("SD", DISK_IOCTL_CTRL_INIT, NULL);
		sd_reader_set(true);
		reader = true;
		LOG_INF("card reader on");
		show_message("Card reader",
			     "The computer has the card.\n\nEject it there, then\nhold BN1.");
	} else {
		sd_reader_set(false);
		reader = false;
		LOG_INF("card reader off");
		mount_card();
		card_in = mounted;
	}
}

/* card detect (GPIO6) */
static void check_card(void)
{
	bool present = disk_access_status("SD") != DISK_STATUS_NOMEDIA;
	bool force = true;

	if (present == card_in) {
		return;
	}
	card_in = present;
	if (reader) {
		LOG_INF("card %s", present ? "inserted" : "removed");
		if (present) {
			/* init the new card */
			disk_access_ioctl("SD", DISK_IOCTL_CTRL_DEINIT, &force);
			disk_access_ioctl("SD", DISK_IOCTL_CTRL_INIT, NULL);
		}
		sd_reader_set(true);	/* reconnect so the host notices */
		return;
	}
	if (!present && mounted) {
		fs_unmount(&mnt);
		mounted = false;
		LOG_INF("card removed");
		show_message("microSD", NO_CARD);
	} else if (present && !mounted) {
		mount_card();
	}
}

static void sd_thread(void *p1, void *p2, void *p3)
{
	enum key key;

	if (IS_ENABLED(CONFIG_APP_SD_READER)) {
		sd_usb_start();
	}
	mount_card();
	card_in = mounted;

	while (true) {
		if (k_msgq_get(&key_q, &key, K_MSEC(500)) != 0) {
			check_card();
		} else if (key == KEY_READER) {
			toggle_reader();
		} else if (reader) {
			continue;
		} else if (!mounted) {
			mount_card();
		} else if (key == KEY_OPEN) {
			open_selected();
		} else if (files.count > 0) {
			files.selected = (files.selected + (key == KEY_NEXT ? 1 : files.count - 1)) %
					 files.count;
			lcd_show_files(&files);
		}
	}
}

K_THREAD_DEFINE(sd_tid, 4096, sd_thread, NULL, NULL, NULL, 9, 0, 0);
