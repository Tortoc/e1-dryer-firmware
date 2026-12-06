# SPDX-License-Identifier: GPL-3.0-or-later
# WLAN-Modul für den E1 (ESP32-S3, ESP-IDF 5.5). Plan: README.md
cmake_minimum_required(VERSION 3.16)
# Version gemeinsam mit der E1-Firmware: einzige Quelle firmware/CMakeLists.txt
file(STRINGS ${CMAKE_CURRENT_LIST_DIR}/../firmware/CMakeLists.txt E1_PROJEKT
     REGEX "^project\\(e1_firmware VERSION")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" PROJECT_VER "${E1_PROJEKT}")
# Versions-Bump dort soll den ESP-Build neu konfigurieren (sonst alte Version)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             ${CMAKE_CURRENT_LIST_DIR}/../firmware/CMakeLists.txt)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(e1_wlan)
