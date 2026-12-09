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

#endif /* APP_SD_H_ */
