# SPDX-License-Identifier: Apache-2.0

target_sources(app PRIVATE
  sd.c
  sd_page.c
)
target_sources_ifdef(CONFIG_APP_SD_READER app PRIVATE sd_usb.c)
