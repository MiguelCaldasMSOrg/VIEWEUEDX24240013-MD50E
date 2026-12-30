# VIEWE UEDX24240013-MD50E

This project provides an Arduino demo built with LVGL 9 and reusable display, encoder, button, Wi-Fi, and Bluetooth LE scaffolding for the VIEWE UEDX24240013-MD50E board.

The board features an ESP32-C3 with 2.4GHz Wi-Fi and Bluetooth 5 (LE), a 1.3-inch 240x240 round display, a rotary encoder, and a button.

**Status:** this version was uploaded to a board and the flash contents verified. The setup network and the Bluetooth device appeared, and both Bluetooth values could be read without pairing. On-screen and input behavior, Wi-Fi setup, and Bluetooth writes have not been confirmed on the hardware.

## Demo

Hold BOOT for 0.8s to open the menu, turn the encoder to choose a screen, and press to open it. A long press on a Wi-Fi screen goes back to the Wi-Fi menu.

| Screen | Turn | Short press |
| --- | --- | --- |
| Value | Change a demo value from 0 to 100 | Switch to Brightness |
| Brightness | Set the backlight from 10% to 100% in 5% steps | Switch to Value |
| Timer | Set the duration from 0:10 to 10:00 in 10s steps | Start, pause, or resume |
| Info | — | — |
| Wi-Fi | Choose a [menu entry](#wi-fi) | Run it |
| Bluetooth | — | — |

- The board starts on Value once Wi-Fi is set up, and on the [setup screen](#setup) until then. Hold BOOT there to use the rest of the demo.
- Presses act on release, so holding BOOT opens the menu without also pressing. Two quick presses count as two presses.
- The countdown keeps running on other screens. When it ends, the demo shows the timer and blinks the backlight until a short press dismisses it, or a long press dismisses it and opens the menu. Turns are ignored during this alert.
- On the Timer screen, turning is ignored while the countdown runs. Turning while it is paused sets a new duration.
- Info shows the chip model and revision, detected flash size, free heap, and uptime, updated live.
- Bluetooth shows whether the board is advertising or a client is connected, with its name.

Value, brightness, and timer settings reset on restart.

## Wi-Fi

| Entry | Action |
| --- | --- |
| Configure | Set up the network from a phone or computer |
| Connect / Disconnect | Connect with the saved credentials and show the status, or disconnect while connected |
| Networks | List nearby networks and their signal strength; turn to scroll, press to scan again |
| Clear | Erase the saved credentials |

Connect and Clear are dimmed until credentials are saved.

At boot, the board connects to the saved network in the background, retrying if the network is out of reach. A failed attempt does not open the setup network. After Disconnect, the board stays disconnected until Connect or a restart. Opening Networks or Configure stops an attempt that has not connected yet; choose Connect to try again.

The status screen shows the network name and, while retrying, why the last try failed; press to try again. Once connected, it shows the IP address, signal strength, and time from NTP. The clock shows UTC; to use another zone, change `timeZone` in `BoardDemo.ino` to a [POSIX TZ string](https://sourceware.org/glibc/manual/latest/html_node/TZ-Variable.html).

### Setup

1. On the setup screen, join the Wi-Fi network **MiguelKnobAP** with the key shown. The key is generated once per board.
2. Your phone may open the setup page by itself; otherwise browse to `http://192.168.4.1`.
3. Pick your network from the list of networks the knob can see, or type its name, and enter its password (none for an open network). **Scan again** refreshes the list. The ESP32-C3 has only 2.4GHz Wi-Fi, so 5GHz networks don't appear, and WEP or WPA-only networks can't be joined.
4. The Bluetooth name field shows the current name; change it if you like. Leave the network name empty to change only the Bluetooth name, then save.

The board saves the credentials only after it has connected with them, and closes the setup network 10s later. If it can't connect within 20s, it keeps the setup network open and shows why. Your phone may drop off the setup network for a moment when the board joins yours, so check the board's screen as well. Leaving the setup screen closes the setup network. The page answers only devices that have joined the setup network, even while the board is also on your network.

[`BoardDemo/DeviceNames.h`](BoardDemo/DeviceNames.h) holds the setup network name and the default Bluetooth name.

**The credentials are stored unencrypted in the board's flash**, in a partition of their own that Clear erases. Anyone with USB access to the board can read them. The setup page uses plain HTTP inside the WPA2-protected setup network. Core Debug Level **Verbose** makes the web server print the submitted password on `Serial`.

## Bluetooth LE

The board advertises as **MiguelKnobBLE**, or the name set on the setup page, with service `aaa9cfe6-6de1-433b-be77-fb93bdbfd349`. Each characteristic holds one byte:

| Characteristic | UUID | Range |
| --- | --- | --- |
| Demo value | `432f7a67-650b-432f-b9ef-5d1bf07fe01e` | 0–100 |
| Brightness | `8d00dcbe-864a-42fb-b0fa-728f45d11c6f` | 10–100 |

Any client can read them and subscribe to notifications. Writing requires pairing: on the first write, the board shows a new 6-digit code to enter on the phone. Out-of-range writes are clamped, and writes that are not exactly one byte are ignored. A test app such as nRF Connect can do all of this.

The board remembers up to 3 paired devices. To remove them, erase the flash while uploading (Arduino IDE **Erase All Flash Before Sketch Upload**, or add `EraseFlash=all` to the board options). That also erases the Wi-Fi credentials, setup key, and Bluetooth name.

## Build and upload

1. Install the Espressif `esp32` Arduino core 3.3.12, the version this sketch was compiled with, using the [Espressif Boards Manager URL](https://espressif.github.io/arduino-esp32/package_esp32_index.json). Older cores may not build the Bluetooth code. Select **ESP32C3 Dev Module** and set **Partition Scheme** to **Huge APP (3MB No OTA/1MB SPIFFS)**.
2. Install **GFX Library for Arduino** by moononournation and **lvgl** 9 using Arduino Library Manager. This sketch was compiled with GFX 1.7.0 and LVGL 9.3.0. Wi-Fi, Bluetooth LE, and the web server come with the core.
3. Open `BoardDemo/BoardDemo.ino`, select the board's port, compile, and upload. The manufacturer recommends holding BOOT while uploading if flashing fails.

The firmware is about 1.8MB and uses about 87KB of static RAM, too large for the default 1.2MB app partition. [`BoardDemo/partitions.csv`](BoardDemo/partitions.csv) replaces the Huge APP partition table, adding a 12KB partition for the Wi-Fi credentials; the Arduino IDE and CLI use it automatically. There is no over-the-air update slot. Free memory with the radios running has not been measured; the Info screen shows it, and the sketch prints it on `Serial` when setup connects.

Arduino CLI equivalent (replace `COMx` with the actual board port). [`BoardDemo/sketch.yaml`](BoardDemo/sketch.yaml) selects the board and partition scheme:

```powershell
arduino-cli compile .\BoardDemo
arduino-cli upload -p COMx .\BoardDemo
```

No `lv_conf.h` is needed. [`BoardDemo/build_opt.h`](BoardDemo/build_opt.h) holds the LVGL settings, and the Espressif core passes it to every compile, including the libraries. `LV_CONF_SKIP` also makes LVGL ignore any `lv_conf.h` in your libraries folder. After editing `build_opt.h`, rebuild from scratch (`arduino-cli compile --clean`).

The manufacturer's README recommends LVGL 8.4.0 and says version 9 is not supported yet. That applies to its `ESP32_Display_Panel` LVGL examples, which this demo does not use: it connects LVGL 9 directly to GFX Library for Arduino.

The manufacturer documents USB CDC On Boot disabled and a 4MB flash size; use its other tool settings if the defaults do not work. The sketch reports initialization and backlight errors, and any radio it does not start, on `Serial` at 115200 baud. With USB CDC On Boot disabled (the default), `Serial` is UART0 (GPIO20 RX, GPIO21 TX). To read it over USB, compile and upload with `--fqbn esp32:esp32:esp32c3:PartitionScheme=huge_app,CDCOnBoot=cdc`.

## Tests

```powershell
python tests\run_tests.py
```

This needs Python 3, a host GCC (`gcc`, `g++`, and `ar` on `PATH`), and the installed LVGL library, found through `arduino-cli` or given with `--lvgl`. It runs the input tests, builds LVGL with `BoardDemo/build_opt.h`, then runs the demo tests against stubbed board hardware, flash storage, web server, Wi-Fi, and Bluetooth, once without and once with saved credentials. The first run compiles all of LVGL; later runs reuse the objects.

## Hardware details and limitations

The manufacturer's [board reference](http://www.display-wiki.com/products/esp32-c3-1.3-knob) and [board repository](https://github.com/VIEWESMART/UEDX24240013-MD50ESP32_1.3inch-Knob) specify an ESP32-C3, a 240x240 GC9A01 SPI display, encoder phases A/B, and a BOOT button. Pin assignments follow their pin tables, plus display reset from the [schematic](docs/SCH-UEDX24240013-MD50E.pdf):

| Component | ESP32-C3 GPIO |
| --- | --- |
| Display SCK / MOSI / CS / DC | 1 / 0 / 10 / 4 |
| Display reset / backlight / TE | 2 / 8 / 5 |
| Encoder A / B | 7 / 6 |
| BOOT button | 9 |

The schematic and the manufacturer's [ESP-IDF LCD driver](https://github.com/VIEWESMART/UEDX24240013-MD50ESP32_1.3inch-Knob/blob/main/examples/ESP-IDF/UEDX24240013-MD50E-SDK-en/components/bsp/bsp_lcd.c) agree on two points:

- **The backlight is active-low.** GPIO8 drives the gate of a high-side P-channel MOSFET (Q1, CJ3407) with a 100K pull-up, so the backlight is off when GPIO8 is high.
- **Display reset is GPIO2**, with a 4.7K pull-up.

The [ESP32_Display_Panel board file](https://github.com/esp-arduino-libs/ESP32_Display_Panel/blob/master/src/board/supported/viewe/BOARD_VIEWE_UEDX24240013_MD50E.h) instead specifies an active-high backlight and no reset GPIO. That contradicts the schematic; this project follows the schematic.

The [manufacturer's example](https://github.com/VIEWESMART/UEDX24240013-MD50ESP32_1.3inch-Knob/blob/main/examples/platformio/encoder13/src/app.cpp) configures the button active-low and uses encoder events, single clicks, double clicks, long presses, and LVGL screens. The demo uses turns, short presses, and long presses. The schematic has external 4.7K pull-ups on both encoder phases and the button, and the sketch also enables the internal ones. It assumes four quadrature transitions per step; direction and detent behavior require verification on the physical board. The encoder is decoded in pin-change interrupts, so turns are counted while the screen redraws. The button is polled in `loop()`, so a very short tap during a large redraw could be missed.

The GFX library uses its generic GC9A01 initialization, which differs from the manufacturer's panel-specific initialization. If colors or orientation are wrong, use the manufacturer's panel initialization, but correct the backlight polarity and reset pin if you start from the ESP32_Display_Panel board file. TE is defined in `BoardPins` but unused.

The ESP32-C3 has 4MB of embedded flash, matching the manufacturer's specification; `esptool` reported this on the board used here. The build instructions use the 4MB settings, and the Info screen shows the detected size.

To save RAM, LVGL renders into a static 240x24 pixel buffer (11,520 bytes) and uses a 32KB memory pool.

`BoardDemo/Board.h` centralizes pin assignments, display and backlight access, and input sampling. `BoardDemo/Inputs.h` contains the quadrature decoder and debounced button logic for reuse. `LvglDisplay.h` connects LVGL to the display, `Ui.h` builds the screens, `Countdown.h` implements the timer, and `BoardDemo.ino` handles modes and input. `WifiStation.h` connects to Wi-Fi, gets network time, and scans; `SetupPortal.h` serves the setup page; `Settings.h` keeps credentials and names in flash; and `BleControl.h` runs the Bluetooth LE service. None of them makes the screen or knob wait for the network. The button also serves as BOOT during startup.

`Board::readEncoder()` returns the net number of steps turned since the previous call. `Board::readButton()` must be called continuously and returns one `ButtonEvent`:

| Event | When it is returned |
| --- | --- |
| `Press` | Every debounced press |
| `Click` | Release of a press shorter than 800ms |
| `DoubleClick` | Instead of `Click`, on release of a second short press started within 400ms of a click |
| `LongPress` | Once, after the button has been held for 800ms; no `Click` follows |

A double click therefore produces `Press`, `Click`, `Press`, `DoubleClick`. `Click` is not delayed to wait for a possible second press.

## Resources

- [VIEWE board repository](https://github.com/VIEWESMART/UEDX24240013-MD50ESP32_1.3inch-Knob) — manufacturer documentation, schematics, libraries, and examples.
- [Board specification](docs/UEDX24240013-MD50E.pdf) and [schematic](docs/SCH-UEDX24240013-MD50E.pdf).
- [LVGL Image Converter](https://lvgl.io/tools/imageconverter)

## License

This project is released under [The Unlicense](LICENSE).
