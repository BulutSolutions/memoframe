# MemoFrame

**Keep notes, formulas and quick reminders in sight on your desk.** MemoFrame turns a Waveshare ESP32-S3-Touch-AMOLED-2.16 into a small display that cycles through your cards. Write them in a browser on your phone or computer. The display works offline, with no account, subscription or app required.

[Watch the 28-second walkthrough](https://github.com/BulutSolutions/memoframe/raw/main/docs/memoframe.mp4) · [Install](#install) · [Sample cards](examples/sample.txt)

<p align="center">
  <img src="docs/images/reminder.png" width="31%" alt="A full-screen note that reads Take a break">
  <img src="docs/images/formula.png" width="31%" alt="Ohm’s law with the formula V = I × R">
  <img src="docs/images/question.png" width="31%" alt="A question about the Red Planet with a tap to reveal prompt">
</p>

*Emulator screenshots. A one-line note fills the display. A second line can show a formula or [reveal an answer when you tap](docs/images/answer.png).*

## Install

You need the **2.16-inch Waveshare board** with a 480 × 480 CO5300 display, 16 MB flash and 8 MB OPI PSRAM, a USB-C data cable and [PlatformIO Core](https://platformio.org/install/cli). Cards live in internal flash. No SD card is required.

> [!WARNING]
> Use a dedicated board. This standalone project writes its own partition table and firmware. Installing it over another system can destroy that installation and its data. Back up the board first. This project does not provide an OTA upgrade for other firmware.

Clone the repository or download and extract the source ZIP. From the folder containing `platformio.ini`, build the firmware and list the serial ports.

```sh
pio run -e memoframe
pio device list
```

Identify your board, replace `PORT` with its actual port and upload over USB.

```sh
pio run -e memoframe -t upload --upload-port PORT
```

The first build downloads the pinned dependencies. Web Manager is included in the firmware. You do not need to upload a separate filesystem image.

## Add your first card

1. Tap the start screen, swipe down and switch on **Web Manager**.
2. Scan the Wi-Fi QR code, stay on the hotspot even if your phone reports no internet, then open **http://192.168.4.1/**.
3. In **Add**, type a note. Leave the bottom field blank for a full-screen reminder, or add a second line for a formula or answer. Select **Save & Preview on Device**.

To add several cards, paste the [sample list](examples/sample.txt) into **Import** and select **Import Lines to Deck**. Each line makes one card. Use ` - ` to separate the two parts.

![A Web Manager library of reminders, formulas and quick facts](docs/images/cards.png)

## Use the touchscreen

| Gesture | Action |
| --- | --- |
| Swipe left or right | Next or previous card |
| Swipe up | Next deck |
| Swipe down | Open Settings |
| Tap a card | Reveal the answer when tap-to-reveal is enabled |
| Long press | Open the clock |
| Hold BOOT for five seconds | Open the system menu |

## Set up your display

- For a rotating list of notes, leave **Reveal** on **Always Show Both Sides**. Reminders appear as the cards cycle. They have no scheduled alerts.
- For a quick quiz, choose **Settings → Study Behavior → Reveal → Tap to Reveal Bottom**. Tap the screen to check your answer.
- Study in order, shuffle, focus on starred cards or mark a difficult card **Hard** to see it more often in **Spaced Repetition** mode.
- Choose a fixed ten seconds per card or let the time follow the amount of text. Use slide, crossfade or instant transitions.
- Adjust text colors, brightness, night dimming and idle screen timeout. Preview the appearance in your browser.
- Organize up to 16 decks with a limit of 500 cards per deck. Available memory and text length also limit the total library size. Use **Import → Export JSON Backup** to save a copy.

<p align="center">
  <img src="docs/images/device-settings.png" width="30%" alt="Device settings with Web Manager switched off">
  <img src="docs/images/colors.png" width="66%" alt="Web Manager color controls and study settings">
</p>

*The Settings screen was captured on the board. Browser images use the embedded Web Manager with sample data. [See the mobile card editor](docs/images/add.png).*

## Use your home Wi-Fi

While connected to the hotspot, open **Settings → Device** in the browser and save your 2.4 GHz network. Turn Web Manager off and on again. It tries saved networks first and opens a hotspot if none is reachable.

On the same local network, scan the address QR code or enter the URL shown on the board. Sign in with **memo** and the session password on the display. To manage the five saved networks, turn Web Manager off, choose **Set up Wi-Fi** on the board and reconnect to the hotspot.

**Privacy.** Wi-Fi starts off. Sessions end after 10 idle minutes or 60 minutes total. Local HTTP is unencrypted. Use a trusted network and keep the device off the public internet. Cards and saved networks stay in device storage, which is unencrypted. Keep JSON backups and connection screens private. The browser supplies local time and the time zone. On a LAN, the firmware uses SNTP for time and mDNS for discovery. Reset requires confirmation on the board and clears cards, settings and saved networks.

## Source and license

This repository contains standalone source. See the [build notes](docs/BUILD.md) and [user guide (TR)](docs/TR.md). The original code and documentation are available under the [MIT License](LICENSE). Fonts, libraries and other components retain their [own licenses](THIRD_PARTY_NOTICES.md).

Another project for the same display is [GeoQuake Lite](https://github.com/BulutSolutions/geoquake-lite).
