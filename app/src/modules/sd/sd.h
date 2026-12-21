/*
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_SD_H_
#define APP_SD_H_

#include <stdbool.h>

/* Start USB: console and card drive */
int sd_usb_start(void);

/* Give the card to the host (true) or take it back (false) */
void sd_reader_set(bool on);

/* True while the host has the card */
bool sd_reader_active(void);

/* microSD app: shown (start) and left (stop) */
void sd_app_start(void);
void sd_app_stop(void);

/* Card activity on LED1/LED2: take the LEDs (true) or give them back (false) */
void sd_usb_leds(bool take);

#endif /* APP_SD_H_ */
