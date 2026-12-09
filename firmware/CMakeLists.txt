# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(e1_firmware VERSION 0.21.0 LANGUAGES C)
if(CMAKE_CROSSCOMPILING)
  enable_language(ASM)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(E1_WARNUNGEN -Wall -Wextra -Wpedantic -Wshadow -Wconversion
    -Wsign-conversion -Wstrict-prototypes -Werror)
if(CMAKE_CROSSCOMPILING)
  set(E1_SPI_SPRACHEN_DEFAULT ON)
else()
  set(E1_SPI_SPRACHEN_DEFAULT OFF)
endif()
option(E1_SPI_SPRACHEN "Zusätzliche Sprachtexte aus dem externen SPI-Flash" ${E1_SPI_SPRACHEN_DEFAULT})
# Varianten (Nutzerentscheidung 2026-11-20):
#  kompakt: E1_SPI_SPRACHEN=ON, E1_CJK=OFF – passt als update.GZH (< 0x38000)
#  voll:    E1_SPI_SPRACHEN=OFF, E1_CJK=ON – alle Sprachen samt Chinesisch,
#           Japanisch, Koreanisch intern; nur per eigenem Bootloader
#           (E1_FW.BIN), ST-Link oder WLAN-Modul (bis 480 KiB)
if(CMAKE_CROSSCOMPILING)
  set(E1_CJK_DEFAULT OFF)
else()
  set(E1_CJK_DEFAULT ON)
endif()
option(E1_CJK "Chinesisch/Japanisch/Koreanisch mit Schriften im internen Flash" ${E1_CJK_DEFAULT})
if(CMAKE_CROSSCOMPILING AND E1_CJK AND E1_SPI_SPRACHEN)
  message(FATAL_ERROR "Volle Variante: E1_CJK=ON nur mit E1_SPI_SPRACHEN=OFF")
endif()

# Hardwareunabhängiger Kern: baut für Host und Cortex-M4.
add_library(e1_core STATIC
  core/src/einstellungen.c
  core/src/heiztakt.c
  core/src/kennblock.c
  core/src/i2c_soft.c
  core/src/kammer.c
  core/src/lcd_ili.c
  core/src/regler.c
  core/src/schutz.c
  core/src/sensor.c
  core/src/speicher.c
  core/src/sprachpaket.c
  core/src/sprachspeicher.c
  core/src/touch_kal.c
  core/src/xpt2046.c
)
target_include_directories(e1_core PUBLIC core/include)
target_compile_options(e1_core PRIVATE ${E1_WARNUNGEN})

if(NOT CMAKE_CROSSCOMPILING)
  option(E1_SANITIZE "Host-Tests mit ASan/UBSan" ON)
  if(E1_SANITIZE)
    set(E1_SAN -fsanitize=address,undefined -fno-sanitize-recover=all)
    target_compile_options(e1_core PRIVATE ${E1_SAN})
    target_link_options(e1_core PUBLIC ${E1_SAN})
  endif()

  enable_testing()
  foreach(name sensor regler heiztakt schutz kammer speicher sprachpaket touch treiber kennblock)
    add_executable(test_${name} tests/test_${name}.c)
    target_link_libraries(test_${name} PRIVATE e1_core m)
    target_compile_options(test_${name} PRIVATE ${E1_WARNUNGEN} ${E1_SAN})
    add_test(NAME ${name} COMMAND test_${name})
  endforeach()
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/sprachpaket-test.bin
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/ressourcen/sprachpaket.py
            ${CMAKE_CURRENT_BINARY_DIR}/sprachpaket-test.bin
    DEPENDS ressourcen/sprachpaket.py ui/e1_texte.c ui/e1_texte.h VERBATIM)
  add_custom_target(sprachpaket_testdaten DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/sprachpaket-test.bin)
  add_dependencies(test_sprachpaket sprachpaket_testdaten)
  target_compile_definitions(test_sprachpaket PRIVATE
    E1_TEST_SPRACHPAKET="${CMAKE_CURRENT_BINARY_DIR}/sprachpaket-test.bin")

  # ---- Oberfläche (LVGL) auf dem Host: UI-Test, Bildschirmfotos, Simulator --
  option(E1_UI "Oberfläche mit LVGL bauen" ON)
  if(E1_UI)
    set(E1_LVGL ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lvgl)
    file(GLOB_RECURSE E1_LVGL_QUELLEN ${E1_LVGL}/src/*.c)
    file(GLOB E1_SCHRIFTEN ui/schriften/*.c)
    add_library(e1_lvgl STATIC ${E1_LVGL_QUELLEN} ${E1_SCHRIFTEN})
    target_include_directories(e1_lvgl SYSTEM PUBLIC
      ${E1_LVGL} ${E1_LVGL}/include ${E1_LVGL}/include/lvgl
      ${CMAKE_CURRENT_SOURCE_DIR}/ui)
    target_compile_definitions(e1_lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
    if(E1_CJK)
      target_compile_definitions(e1_lvgl PUBLIC E1_CJK)
    endif()
    find_package(PkgConfig)
    if(PkgConfig_FOUND)
      pkg_check_modules(SDL2 IMPORTED_TARGET sdl2)
    endif()
    if(SDL2_FOUND)
      target_compile_definitions(e1_lvgl PUBLIC E1_SIMULATOR)
      target_link_libraries(e1_lvgl PUBLIC PkgConfig::SDL2)
    endif()

    add_library(e1_ui STATIC ui/e1_ui.c ui/e1_texte.c ui/logo/e1_logo.c)
    if(E1_SPI_SPRACHEN)
      target_compile_definitions(e1_ui PRIVATE E1_SPI_SPRACHEN)
    endif()
    target_include_directories(e1_ui PUBLIC ui)
    target_link_libraries(e1_ui PUBLIC e1_lvgl e1_core)
    target_compile_options(e1_ui PRIVATE ${E1_WARNUNGEN} ${E1_SAN})

    add_library(e1_sim STATIC app/e1_app.c app/e1_konsole.c sim/ersatzkammer.c sim/hal_sim.c sim/szenario.c
      sim/kopflos.c)
    target_include_directories(e1_sim PUBLIC sim app)
    target_link_libraries(e1_sim PUBLIC e1_ui m)
    target_compile_options(e1_sim PRIVATE ${E1_WARNUNGEN} ${E1_SAN})

    add_executable(test_ui tests/test_ui.c)
    target_link_libraries(test_ui PRIVATE e1_sim)
    target_compile_options(test_ui PRIVATE ${E1_WARNUNGEN} ${E1_SAN})
    if(NOT E1_SPI_SPRACHEN)
      add_test(NAME ui COMMAND test_ui)
    endif()
    if(E1_SPI_SPRACHEN)
      add_executable(test_sprach_spi tests/test_sprach_spi.c)
      target_link_libraries(test_sprach_spi PRIVATE e1_sim)
      target_compile_options(test_sprach_spi PRIVATE ${E1_WARNUNGEN} ${E1_SAN})
      target_compile_definitions(test_sprach_spi PRIVATE
        E1_TEST_SPRACHPAKET="${CMAKE_CURRENT_BINARY_DIR}/sprachpaket-test.bin")
      add_dependencies(test_sprach_spi sprachpaket_testdaten)
      add_test(NAME sprach_spi COMMAND test_sprach_spi)
    endif()

    add_executable(e1_bildschirmfotos sim/bildschirmfotos.c)
    target_link_libraries(e1_bildschirmfotos PRIVATE e1_sim)
    target_compile_definitions(e1_bildschirmfotos PRIVATE E1_VERSION="${PROJECT_VERSION}")
    target_compile_options(e1_bildschirmfotos PRIVATE ${E1_WARNUNGEN} ${E1_SAN})

    if(SDL2_FOUND)
      add_executable(e1_simulator sim/sim_main.c)
      target_link_libraries(e1_simulator PRIVATE e1_sim)
      target_compile_definitions(e1_simulator PRIVATE E1_VERSION="${PROJECT_VERSION}")
      target_compile_options(e1_simulator PRIVATE ${E1_WARNUNGEN})
    else()
      message(STATUS "SDL2 nicht gefunden: e1_simulator wird nicht gebaut")
    endif()
  endif()
endif()

# ---- Gerätefirmware (nur Cross-Build) --------------------------------------
if(CMAKE_CROSSCOMPILING)
  # 0x08000000: ersetzt den Original-Bootloader (eigenständig, nur per SWD).
  # 0x08008000: hinter dem Original-Bootloader (wie die Originalanwendung).
  # Festlegung (2026-11-17, nach dem Flash-Backup): Das Gerät nutzt
  # 0x08008000 (build/arm-boot), der Original-Bootloader bleibt erhalten.
  # Der Standard 0x08000000 dient der QEMU-Startprobe ohne Bootloader.
  set(E1_FLASH_START "0x08000000" CACHE STRING "Startadresse der Firmware im Flash")
  set(E1_TP ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(E1_LD_START ${E1_FLASH_START})
  # Kompakt bis zur 256-KiB-Grenze (update.GZH), voll bis Flashende (512 KiB)
  if(E1_CJK)
    set(E1_LD_LAENGE "512K - (${E1_FLASH_START} - 0x08000000)")
  else()
    set(E1_LD_LAENGE "256K - (${E1_FLASH_START} - 0x08000000)")
  endif()
  configure_file(platform/stm32f401/stm32f401.ld.in
                 ${CMAKE_CURRENT_BINARY_DIR}/stm32f401.ld @ONLY)
  # Eigener Bootloader: immer 0x08000000, Sektor 0–1 (32 KiB)
  set(E1_LD_START 0x08000000)
  set(E1_LD_LAENGE 32K)
  configure_file(platform/stm32f401/stm32f401.ld.in
                 ${CMAKE_CURRENT_BINARY_DIR}/e1_bootloader.ld @ONLY)
  # Anwendung immer hinter dem Bootloader (Installationsprogramm)
  set(E1_LD_START 0x08008000)
  set(E1_LD_LAENGE 224K)
  configure_file(platform/stm32f401/stm32f401.ld.in
                 ${CMAKE_CURRENT_BINARY_DIR}/e1_anwendung.ld @ONLY)

  # Gemeinsame Einstellungen für Gerätefirmware-Images. Optional:
  # START <Adresse> LD <Linkerskript> ART <1 Anwendung | 2 Bootloader>
  function(e1_geraet name)
    cmake_parse_arguments(G "" "START;LD;ART" "" ${ARGN})
    if(NOT G_START)
      set(G_START ${E1_FLASH_START})
    endif()
    if(NOT G_LD)
      set(G_LD ${CMAKE_CURRENT_BINARY_DIR}/stm32f401.ld)
    endif()
    if(NOT G_ART)
      set(G_ART 1)
    endif()
    add_executable(${name} ${G_UNPARSED_ARGUMENTS}
      platform/stm32f401/plattform.c
      platform/stm32f401/debug.c
      platform/stm32f401/kennblock_bild.c
      ${E1_TP}/cmsis-device-f4/Source/Templates/system_stm32f4xx.c
      ${E1_TP}/cmsis-device-f4/Source/Templates/gcc/startup_stm32f401xc.s
    )
    set_target_properties(${name} PROPERTIES SUFFIX ".elf")
    target_include_directories(${name} PRIVATE platform/stm32f401)
    target_include_directories(${name} SYSTEM PRIVATE
      ${E1_TP}/CMSIS_6/CMSIS/Core/Include
      ${E1_TP}/cmsis-device-f4/Include
      ${E1_TP}/stm32f4xx-hal-driver/Inc
    )
    target_compile_definitions(${name} PRIVATE
      STM32F401xC HSE_VALUE=25000000U
      USER_VECT_TAB_ADDRESS "VECT_TAB_OFFSET=(${G_START}U-0x08000000U)"
      E1_VERSION="${PROJECT_VERSION}" E1_BILD_START=${G_START}u E1_BILD_ART=${G_ART}
    )
    target_link_libraries(${name} PRIVATE e1_core)
    target_link_options(${name} PRIVATE
      -T${G_LD}
      --specs=nano.specs -Wl,--no-warn-rwx-segments
      -Wl,--gc-sections -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${name}.map
      -Wl,--print-memory-usage
    )
    set_property(TARGET ${name} APPEND PROPERTY LINK_DEPENDS ${G_LD})
    # .bin erzeugen, Länge/CRC in den Kennblock (bin und elf gleich)
    set(bin ${CMAKE_CURRENT_BINARY_DIR}/${name}.bin)
    set(kb ${CMAKE_CURRENT_BINARY_DIR}/${name}.kennblock)
    add_custom_command(TARGET ${name} POST_BUILD
      COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${name}> ${bin}
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/werkzeuge/kennblock.py
              setzen ${bin} ${kb}
      COMMAND ${CMAKE_OBJCOPY} --update-section .e1_kennblock=${kb} $<TARGET_FILE:${name}>
      COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${name}>
      VERBATIM)
  endfunction()

  option(E1_BOX_SCHALTER "Box-Schalter an PA13/PA14 lesen (schaltet SWD ab!)" ON)
  # SWD-Fenster: so lange bleibt SWD nach dem Start frei, erst dann werden die
  # Box-Schalter gelesen. Seit 0.17.6 0 = sofort (Nutzerentscheidung
  # 2026-12-06): Das WLAN-Modul flasht über den ROM-Bootloader, der
  # ST-Link-Notweg geht über die BOOT0-Brücke. Für SWD-Entwicklung z. B.
  # -DE1_SWD_FENSTER_MS=30000 setzen.
  set(E1_SWD_FENSTER_MS "0" CACHE STRING "SWD-Fenster nach dem Start (ms)")

  # Eigener Bootloader (Sektor 0–1): Heizung aus, Anwendung prüfen/starten,
  # Update per USB-Stick (boot/README.md).
  set(E1_TUSB ${E1_TP}/tinyusb/src)
  set(E1_FATFS ${E1_TP}/fatfs/source)
  e1_geraet(e1_bootloader START 0x08000000 LD ${CMAKE_CURRENT_BINARY_DIR}/e1_bootloader.ld ART 2
    boot/e1_boot.c boot/boot_anzeige.c boot/flash_intern.c boot/usb_stick.c
    platform/stm32f401/lcd_geraet.c
    ${E1_TUSB}/tusb.c ${E1_TUSB}/common/tusb_fifo.c ${E1_TUSB}/host/usbh.c
    ${E1_TUSB}/class/msc/msc_host.c
    ${E1_TUSB}/portable/synopsys/dwc2/hcd_dwc2.c ${E1_TUSB}/portable/synopsys/dwc2/dwc2_common.c
    ${E1_FATFS}/ff.c ${E1_FATFS}/ffunicode.c)
  target_include_directories(e1_bootloader PRIVATE boot)
  target_include_directories(e1_bootloader SYSTEM PRIVATE ${E1_TUSB} ${E1_FATFS})

  # Installationsprogramm (Phase 3): Anwendung für 0x08008000 mit
  # eingebettetem Bootloader; als update.GZH über den Chitu-Bootloader.
  set(E1_BL_C ${CMAKE_CURRENT_BINARY_DIR}/e1_bootloader_bild.c)
  add_custom_command(OUTPUT ${E1_BL_C}
    COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/werkzeuge/bin_als_c.py
            ${CMAKE_CURRENT_BINARY_DIR}/e1_bootloader.bin ${E1_BL_C} e1_bootloader_bild
    DEPENDS e1_bootloader ${CMAKE_CURRENT_SOURCE_DIR}/werkzeuge/bin_als_c.py
    VERBATIM)
  e1_geraet(e1_bootinstaller START 0x08008000 LD ${CMAKE_CURRENT_BINARY_DIR}/e1_anwendung.ld
    boot/installer.c boot/boot_anzeige.c boot/flash_intern.c platform/stm32f401/lcd_geraet.c
    ${E1_BL_C})
  target_include_directories(e1_bootinstaller PRIVATE boot)
  target_compile_definitions(e1_bootinstaller PRIVATE E1_FLASH_GESCHUETZT_BIS=0x08000000u)

  # Erstes Testbild: nur Takt, UART/RAM-Log, Heizung fest aus.
  e1_geraet(e1_lebenszeichen app/lebenszeichen.c)

  # Oberfläche (LVGL) für das Gerät
  set(E1_LVGL ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lvgl)
  file(GLOB_RECURSE E1_LVGL_QUELLEN ${E1_LVGL}/src/*.c)
  file(GLOB E1_SCHRIFTEN ui/schriften/*.c)
  add_library(e1_lvgl STATIC ${E1_LVGL_QUELLEN} ${E1_SCHRIFTEN})
  target_include_directories(e1_lvgl SYSTEM PUBLIC
    ${E1_LVGL} ${E1_LVGL}/include ${E1_LVGL}/include/lvgl
    ${CMAKE_CURRENT_SOURCE_DIR}/ui)
  target_compile_definitions(e1_lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
  if(E1_CJK)
    target_compile_definitions(e1_lvgl PUBLIC E1_CJK)
  endif()
  add_library(e1_ui STATIC ui/e1_ui.c ui/e1_texte.c ui/logo/e1_logo.c)
  if(E1_SPI_SPRACHEN)
    target_compile_definitions(e1_ui PRIVATE E1_SPI_SPRACHEN)
  endif()
  target_include_directories(e1_ui PUBLIC ui)
  target_link_libraries(e1_ui PUBLIC e1_lvgl e1_core)
  target_compile_options(e1_ui PRIVATE ${E1_WARNUNGEN})

  # LTO für die Gerätefirmware samt Oberfläche und LVGL (2026-11-20: spart
  # ~10 KB Flash). Bootloader, Installationsprogramm und Kern bleiben ohne.
  # Ohne check_ipo_supported: dessen Testprogramm lässt sich bare-metal
  # nicht linken; arm-none-eabi-gcc kann LTO.
  option(E1_LTO "Link-Time-Optimierung der Gerätefirmware" ON)
  if(E1_LTO)
    set_property(TARGET e1_lvgl e1_ui PROPERTY INTERPROCEDURAL_OPTIMIZATION ON)
  endif()

  # Vollständige Gerätefirmware
  e1_geraet(e1_firmware app/main.c app/e1_app.c app/e1_konsole.c platform/stm32f401/hal_geraet.c
    platform/stm32f401/lcd_geraet.c)
  target_include_directories(e1_firmware PRIVATE app)
  target_link_libraries(e1_firmware PRIVATE e1_ui)
  if(E1_LTO)
    set_property(TARGET e1_firmware PROPERTY INTERPROCEDURAL_OPTIMIZATION ON)
  endif()
  if(E1_BOX_SCHALTER)
    target_compile_definitions(e1_firmware PRIVATE E1_BOX_SCHALTER
      E1_SWD_FENSTER_MS=${E1_SWD_FENSTER_MS}u)
  endif()
  set_source_files_properties(app/main.c app/lebenszeichen.c app/e1_app.c app/e1_konsole.c
    platform/stm32f401/plattform.c platform/stm32f401/debug.c platform/stm32f401/kennblock_bild.c
    boot/e1_boot.c boot/boot_anzeige.c boot/flash_intern.c boot/usb_stick.c boot/installer.c
    platform/stm32f401/hal_geraet.c platform/stm32f401/lcd_geraet.c PROPERTIES COMPILE_OPTIONS "${E1_WARNUNGEN}")
endif()
