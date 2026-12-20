#-------------------------------------------------------------------------------
# efz-handson application
#
# Copyright (c) 2021 Nordic Semiconductor ASA
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.13.1)

# Snippets in snippets/, e.g. -S sd-usb
list(APPEND SNIPPET_ROOT ${CMAKE_CURRENT_LIST_DIR})

# 1.8" ST7735 by default, override with -DEXTRA_DTC_OVERLAY_FILE
if(NOT DEFINED EXTRA_DTC_OVERLAY_FILE)
  set(EXTRA_DTC_OVERLAY_FILE boards/efz_esp32s3_st7735_128x160.overlay)
endif()

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(app LANGUAGES C)

target_include_directories(app PRIVATE src)
target_sources(app PRIVATE
  src/main.c
  src/lcd/lcd_show.c
)

# Modules
target_sources_ifdef(CONFIG_APP_MODULE_ENV app PRIVATE
  src/modules/env/env.c
  src/modules/env/env_page.c
)
add_subdirectory_ifdef(CONFIG_APP_MODULE_SD src/modules/sd)
add_subdirectory_ifdef(CONFIG_APP_MODULE_LIGHT src/modules/light)
target_sources_ifdef(CONFIG_APP_MODULE_IO app PRIVATE
  src/modules/io/io.c
  src/modules/io/io_page.c
)

# The code below locates the git index file for this repository and adds it as a dependency for
# the application VERSION file so that if the repo has a new commit added, even if no files in
# the build have changed, the application version file will be regenerated with the new git commit
find_package(Git QUIET)
if(GIT_FOUND)
  execute_process(
    COMMAND ${GIT_EXECUTABLE} rev-parse --absolute-git-dir
    WORKING_DIRECTORY .
    OUTPUT_VARIABLE application_git_dir
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_STRIP_TRAILING_WHITESPACE
    ERROR_VARIABLE stderr
    RESULT_VARIABLE return_code
  )
  # If there is an error e.g. it is not a git repo, we just silently ignore it and continue
  # without a dependency, this will be the case with freestanding applications.
  if(NOT return_code)
    if(NOT "${stderr}" STREQUAL "")
      message(WARNING "Application build version git rev-parse warned: ${stderr}")
    endif()

    set_property(TARGET app_version_h PROPERTY APP_VERSION_DEPENDS ${application_git_dir}/index)
  endif()
endif()
