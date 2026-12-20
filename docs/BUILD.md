# Building MemoFrame

Use the [USB installation guide](../README.md#install) for a dedicated Waveshare ESP32-S3-Touch-AMOLED-2.16. The project pins the platform and direct dependencies in [platformio.ini](../platformio.ini). The firmware uses the [standalone 16 MB partition layout](../partitions/standalone_16MB.csv). The application slot starts at 0x10000. LittleFS uses the partition labeled spiffs.

On first boot the app formats a blank library partition. If a nonblank partition cannot be mounted, it avoids formatting it and shows temporary defaults. Back up the existing installation before troubleshooting storage problems.

## Optional development checks

From the repository root, with PlatformIO Core installed, run the following commands. They do not write to a board.

```sh
pio run -e memoframe
pio test -e native
python3 tools/test_reliability_contract.py
python3 tools/test_web_settings.py
python3 tools/test_font_coverage.py
python3 tools/test_web_session.py
```

The optional checks use a C++17 compiler, Node.js, Python 3, fontTools and Playwright with Chromium. The browser check supplies simulated responses to the actual web interface. You can set CHROMIUM_PATH to an installed Chromium executable.

## What was exercised

On a development board, the standalone firmware loaded a 500-card deck in a phone browser over the device hotspot. A separate deck-count test reached 16 decks. These checks used short sample text and a board with an existing storage layout. They do not establish a maximum byte capacity or validate a fresh installation over other firmware. The home-network login flow was simulated in a browser. The public source includes font naming adjustments made after the device run.

## Changing dependencies

You can change the library entries or platform in platformio.ini and rebuild from source. To replace the Arduino core, configure PlatformIO to use your compatible framework package, clean the build with `pio run -e memoframe -t clean`, then run the build command again. Review the [component notices](../THIRD_PARTY_NOTICES.md) before redistributing a build.
