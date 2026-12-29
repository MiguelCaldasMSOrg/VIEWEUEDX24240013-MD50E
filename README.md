# VIEWE UEDX24240013-MD50E

This project provides an Arduino demo built with LVGL 9 and reusable display, encoder, and button scaffolding for the VIEWE UEDX24240013-MD50E board.

The board features an ESP32-C3, a 1.3-inch 240x240 round display, a rotary encoder, and a button. It does not support touch input.

## Demo

Hold BOOT for 0.8s to open the menu, turn the encoder to choose a screen, and press to open it.

| Screen | Turn | Short press |
| --- | --- | --- |
| Value (startup) | Change a demo value from 0 to 100 | Switch to Brightness |
| Brightness | Set the backlight from 10% to 100% in 5% steps | Switch to Value |
| Timer | Set the duration from 0:10 to 10:00 in 10s steps | Start, pause, or resume |
| Info | — | — |

- Presses act on release, so holding BOOT opens the menu without also pressing. Two quick presses count as two presses; there is no double-click gesture.
- The countdown keeps running on other screens. When it ends, the demo shows the timer and blinks the backlight until a short press dismisses it, or a long press dismisses it and opens the menu. Turns are ignored during this alert.
- Turning is ignored while the timer runs. Turning while it is paused sets a new duration.
- Info shows the chip model and revision, detected flash size, free heap, and uptime, refreshed every second.

Settings reset on restart.

## Build and upload

1. Install the Espressif `esp32` Arduino core, version 3.1.0 or later, using the [Espressif Boards Manager URL](https://espressif.github.io/arduino-esp32/package_esp32_index.json). Select **ESP32C3 Dev Module**.
2. Install **GFX Library for Arduino** by moononournation and **lvgl** 9 using Arduino Library Manager. This sketch was compiled with GFX 1.7.0, LVGL 9.3.0, and Espressif core 3.3.12.
3. Open `BoardDemo/BoardDemo.ino`, select the board's port, compile, and upload. The manufacturer recommends holding BOOT while uploading if flashing fails. The demo uses the normal default partition scheme; no custom partition file is required.

Arduino CLI equivalent (replace `COMx` with the actual board port):

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32c3 .\BoardDemo
arduino-cli upload --fqbn esp32:esp32:esp32c3 -p COMx .\BoardDemo
```

No `lv_conf.h` is needed. [`BoardDemo/build_opt.h`](BoardDemo/build_opt.h) holds the LVGL settings, and the Espressif core passes it to every compile, including the libraries. `LV_CONF_SKIP` also makes LVGL ignore any `lv_conf.h` in your libraries folder. After editing `build_opt.h`, rebuild from scratch (`arduino-cli compile --clean`).

The manufacturer's README recommends LVGL 8.4.0 and says version 9 is not supported yet. That applies to its `ESP32_Display_Panel` LVGL examples, which this demo does not use: it connects LVGL 9 directly to GFX Library for Arduino.

The manufacturer documents USB CDC On Boot disabled and a 4MB flash size; use its other tool settings if the defaults do not work. The sketch reports display initialization errors on `Serial` at 115200 baud; the serial interface depends on the selected USB CDC setting and connection.

## Tests

```powershell
python tests\run_tests.py
```

This needs Python 3, a host GCC (`gcc`, `g++`, and `ar` on `PATH`), and the installed LVGL library, found through `arduino-cli` or given with `--lvgl`. It builds LVGL with `BoardDemo/build_opt.h`, then runs the input tests and the demo tests against stubbed board hardware. The first run compiles all of LVGL; later runs reuse the objects.

## Hardware details and limitations

The [manufacturer's board reference](http://www.display-wiki.com/products/esp32-c3-1.3-knob) specifies an ESP32-C3, a 240x240 GC9A01 SPI display with no touch, encoder phases A/B, and a BOOT button. The [manufacturer's board repository](https://github.com/VIEWESMART/UEDX24240013-MD50ESP32_1.3inch-Knob) reports the same display and no-touch specification. Pin assignments follow their pin tables, plus display reset from the [schematic](docs/SCH-UEDX24240013-MD50E.pdf):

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

The GFX library uses its generic GC9A01 initialization, which differs from the manufacturer's panel-specific initialization. Display colors, orientation, initialization, reset, PWM brightness, and input behavior have not been observed on this board. If needed, use the manufacturer's panel initialization, but correct the backlight polarity and reset pin if you start from the ESP32_Display_Panel board file. TE is defined in `BoardPins` but unused. The board reference's introductory touchscreen description conflicts with its explicit “No touch” specification and the board repository; this project does not enable touch.

The schematic lists a Z25Q64 flash chip (64Mbit, 8MB), while the manufacturer's specifications list 4MB. On the one unit checked with `esptool`, the ESP32-C3 reports 4MB of embedded flash. The Info screen shows the detected size; the build instructions here keep the 4MB settings.

The ESP32-C3 has no PSRAM, so LVGL renders into a static 240x24 pixel buffer (11,520 bytes) and uses a 32KB memory pool.

`BoardDemo/Board.h` centralizes pin assignments, display and backlight access, and input sampling. `BoardDemo/Inputs.h` contains the quadrature decoder and debounced button logic for reuse. `LvglDisplay.h` connects LVGL to the display, `Ui.h` builds the screens, `Countdown.h` implements the timer, and `BoardDemo.ino` handles modes and input. The button also serves as BOOT during startup.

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
