# Third-party notices

The [MIT license](LICENSE) covers original MemoFrame code and documentation. Components below retain their own licenses. This repository distributes source and embedded UI assets. PlatformIO installs the framework and direct libraries specified in [platformio.ini](platformio.ini) at build time.

## Included assets

- [Coloris 0.25.0](third_party/coloris/README.md) provides the offline color picker. Its [MIT license](third_party/coloris/LICENSE) covers the vendored files and their embedded copies.
- [Noto Sans](licenses/font-notosans.txt) includes a Latin and Turkish character subset. Copyright 2015–2021 Google LLC. The [Audiowide](licenses/font-audiowide.txt) subset is named **MemoFrame Display**. The [DSEG7 Classic Bold](licenses/font-dseg.txt) subset is named **MemoFrame Digits**. These subsets and their embedded font data remain under the SIL Open Font License 1.1. The unmodified Audiowide font is also included under its original name.
- [Material Symbols Outlined](fonts/MATERIAL_SYMBOLS_LICENSE.txt), copyright 2026 Google LLC, is a subset of the original icon font under Apache-2.0. The subset appears in the web UI and its embedded header.
- The [time zone table](src/hande_tz_db.h) contains rules derived from [IANA tzdata](https://www.iana.org/time-zones) 2026f. The header records conversion details and exceptions.

## Build dependencies

| Component | License or notices |
| --- | --- |
| Arduino core for ESP32 | [LGPL](licenses/arduino-esp32.txt) |
| ESP-IDF and Espressif Wi-Fi | [ESP-IDF](licenses/esp-idf-apache.txt), [Wi-Fi](licenses/esp32-wifi-lib.txt) |
| LVGL 9.5.0 | [MIT](licenses/lvgl.txt) |
| ArduinoJson 7.0.3 | [MIT](licenses/arduinojson.txt) |
| Arduino GFX 1.4.9 | [BSD](licenses/arduino_gfx.txt) |
| SensorLib 0.3.3 and XPowersLib 0.2.9 | [SensorLib](licenses/sensorlib.txt), [XPowersLib](licenses/xpowerslib.txt) |
| LVGL fonts and rendering | [Montserrat](licenses/font-montserrat.txt), [Font Awesome](licenses/font-awesome.txt), [stb_truetype](licenses/stb_truetype.txt), [QR Code generator](licenses/qrcodegen.txt) |
| Filesystem | [esp_littlefs](licenses/esp_littlefs.txt), [littlefs](licenses/littlefs.txt) |
| Runtime and networking | [FreeRTOS](licenses/freertos.txt), [lwIP](licenses/lwip.txt), [Mbed TLS](licenses/mbedtls.txt), [wpa_supplicant](licenses/wpa_supplicant.txt), [Newlib](licenses/newlib.txt), [TLSF](licenses/tlsf.txt), [Xtensa](licenses/xtensa.txt) |

See the [build notes](docs/BUILD.md) for rebuilding the application with modified dependencies.
