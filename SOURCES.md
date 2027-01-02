# Sources and testing notes

## Hardware

- [Waveshare 29667 documentation](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2), [resources](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2/Resources-And-Documents) and [Arduino examples](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2/Arduino). The board has a 240 × 320 display, ESP32-S3R8, 16 MB flash and 8 MB PSRAM.
- [V1 schematic](https://files.waveshare.com/wiki/ESP32-S3-LCD-2/ESP32-S3-Touch-LCD-2-SchDoc.pdf) and [V2 schematic](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2/ESP32-S3-Touch-LCD-2_V2.pdf). V1 lists LCD_RST and BOOT on IO0, TP_INT on IO46 and SD_CS on IO41. V2 adds TE and charge detection. The firmware leaves TE, charging and GPIO0 alone. The reference example uses an active-high backlight.
- The [Waveshare archive](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2/ESP32-S3-Touch-LCD-2-Demo.zip) includes Arduino examples 01_factory, 02_gfx_helloworld, 07_lvgl_brightness and 08_lvgl_example, plus Arduino/libraries/bsp_cst816. The archive had no commit ID. CRC32 values were 3033179328 for bsp_cst816.cpp and 1794808991 for the header. The examples set both reset pins to −1. Rotation 1 maps coordinates to y and 239−x. See [Arduino_GFX rotation](https://github.com/moononournation/Arduino_GFX/blob/master/src/display/Arduino_ST7789.cpp). The driver uses SPI and Wire. The project uses technical information from the examples without distributing the vendor code.

## Projects reviewed

The links point to the revisions reviewed. This project implements its own communication, decoders and screens. It does not redistribute code, artwork, interface layouts or firmware from the projects below.

| Repository and commit | Files reviewed | License and relevance |
|---|---|---|
| [marius-coding/obd2_tool](https://github.com/marius-coding/obd2_tool/tree/ac403c51f2c9919003751e6afaa4b2c13ba76b77) | `docs/BLE_CONNECTION.md`, `driver/ble_connection.py`, `LICENSE` | BSD-3-Clause. Vgate iCar Pro 4.0 testing, names, UUIDs and GATT properties. |
| [erdemerciyas/ESP32-S3-OBD2](https://github.com/erdemerciyas/ESP32-S3-OBD2/tree/0c0d2aa218fe48d41a01df1b9dcdeb997dbc6649) | `main/obd/ble_obd.c`, `main/obd/elm327.c`, `LICENSE` | MIT. FFF0, prompts and timeouts on a different board with a 2.1″ display. DTC and Wi-Fi features were outside the review. |
| [miskibin/obd2-dashboard](https://github.com/miskibin/obd2-dashboard/tree/1c9326f0e33949312b4240f793578f143e9dc602) | `docs/research-multibrand-extended-pids.md` §4, `app/src/main/java/com/miskibin/obd2dashboard/obd/VagPids.kt`, `…/ble/GattProfiles.kt` | No LICENSE file found in the reviewed tree. The document distinguishes signed and unsigned 114E and 114F values. The code treats 1ABE and 2609 as signed. These assumptions still need CFFB validation. |
| [v-cu/dpf-load-monitor-wide](https://github.com/v-cu/dpf-load-monitor-wide/tree/f902045bfedbd54d6e3c7fa0d69ec55e868ed1a8) | `firmware/main/can_dpf.c`, `LICENSE.txt` | CC BY-NC-SA 4.0. Compared soot mass conversions and the handling of separate CAN parameters. |
| [pashokitsme/vagcan](https://github.com/pashokitsme/vagcan/tree/81893f6c3d492ff670f7d0c9c7418cb46dfb4455) | `crates/uds/vag-uds-client/src/guard.rs`, `LICENSE` | PolyForm Noncommercial 1.0.0. Reviewed command restrictions. This monitor allows a smaller set. |
| [JMuffin/OBD2bridge](https://github.com/JMuffin/OBD2bridge/tree/ef3ea545bb87edb661aebeb0f3251ab9772aa600) | `obd2bridge_gps_webpanel.ino`, `LICENSE` | GPL-3.0. Compared reply filters and BLE buffering. |
| [yangosoft/dpf](https://github.com/yangosoft/dpf/tree/60e08356391be4d862cdbe53ef4862fd81cfc7e6) | `src/dpf.cpp` | No license found. Reading 114F on a CAGA engine does not establish how CFFB handles it. |

## CFFB soot readings

The project brief and the [Audi Q3 table](https://github.com/miskibin/obd2-dashboard/blob/1c9326f0e33949312b4240f793578f143e9dc602/docs/research-multibrand-extended-pids.md) informed these four candidate queries. The two data bytes follow the 62 response and the echoed identifier. The ranges describe the encoding only. They are unsuitable as filter limits or validation criteria.

| Query | Soot mass | Reference | Format | Range in grams | CFFB status |
|---|---|---|---|---|---|
| 22114F | Calculated | Q3 and CAGA comparison | 2 BE, U16 or S16 ÷ 100 | 0…655.35 or −327.68…327.67 | Signedness unresolved |
| 222609 | Calculated | Q3 and VagPids.kt | 2 BE, S16 ÷ 100 | −327.68…327.67 | Experimental |
| 22114E | Measured | Q3 | 2 BE, S16 ÷ 100 | −327.68…327.67 | Experimental |
| 221ABE | Measured | Q3 and VagPids.kt | 2 BE, S16 ÷ 100 | −327.68…327.67 | Experimental |

The Q3 report describes a dependency on extended sessions for 114E and 114F. The firmware keeps the current session. A refusal or missing response ends that attempt. Below 0x8000, both interpretations of 114F agree. Low positive values cannot resolve signedness. Check BLE compatibility and the 11-bit CAN profile (500 kbit/s, 7E0 → 7E8) on the target vehicle.

## Build dependencies

- [PlatformIO espressif32 6.9.0](https://github.com/platformio/platform-espressif32/tree/v6.9.0) (Apache-2.0) and [Arduino-ESP32 2.0.17](https://github.com/espressif/arduino-esp32/tree/2.0.17) (package 3.20017.241212+sha.dcc1105b, LGPL-2.1). ESP-IDF components have separate notices. The project uses SPI, Wire, Preferences and USB CDC. You can rebuild and relink it with a modified framework.
- [NimBLE-Arduino 1.4.3](https://github.com/h2zero/NimBLE-Arduino/tree/1.4.3) (Apache-2.0) from PlatformIO. The review covered NimBLEClient.h, NimBLEScan.h, NimBLERemoteCharacteristic.h and NimBLEAddress.h. See [third-party licenses](licenses/README.md) for individual notices.
- tools/Font.cs generated src/s3/font.inc from DejaVu Sans Condensed Bold 2.37, DejaVuSansCondensed-Bold.ttf, SHA-256 38098d0b8edd8430a0f53fb2831b5d36037563a998a620d3c87a4d7591766d20. Copyright 2003 Bitstream, Inc., 2006 Tavmjong Bah. DejaVu changes are public domain. See [the font license](licenses/DejaVu.txt). The bitmap table is included in the source tree.

## Regeneration and warm-up

[SAE J1979-DA, table B118, page 87](https://f30.bimmerpost.com/forums/attachment.php?attachmentid=1800282&d=1523076762#page=87) defines the PID 8B flags. CFFB support is unconfirmed. The automatic test includes 0180 and conditionally 018B.

[ScanGauge for the 2015 Passat TDI SE](https://www.scangauge.com/xgauge/dpf-regen-onoff-2015-vw-passat-tdi-se-2-0l-diesel/) lists 229D63. This has not been validated on the 2012 CFFB. The monitor keeps the raw response without assigning a status bit.

The early warning draws on [the v-cu project](https://github.com/v-cu/dpf-load-monitor-wide/blob/main/firmware/main/ui_logic.c#L355-L418). The soot drop criteria and fallback alert remain experimental.

## Engine readings and updates

Oil, turbo temperature, intake and voltage readings follow [v-cu/can_dpf.c](https://github.com/v-cu/dpf-load-monitor-wide/blob/main/firmware/main/can_dpf.c). Mapping MAP and atmospheric pressure to 0B and 33 in the F4xx range remains unverified on CFFB. The monitor uses read service 22 and selected OBD queries. [ESP-IDF OTA](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html) updates the display firmware only. Waveshare 0.24 also supports confirmed fault clearing as documented in the quick start.

## Engine fault viewer

The [ELM327L datasheet](https://www.elmelectronics.com/wp-content/uploads/2017/04/ELM327L_DSB.pdf#page=36) describes CAN trouble code counts and encoding. See also the [SAE P-code list](https://bmwtechinfo.bmwgroup.com/sib_attachments/B123214_SAE_P-Code_List.pdf) for code definitions. Short English and Polish labels are stored in src/s3/faults.inc.

## Waveshare 0.24 scan

See [OBD service and PID tables](https://python-obd.readthedocs.io/en/latest/Command%20Tables/) and [UDS client services](https://udsoncan.readthedocs.io/en/latest/udsoncan/client.html). The adapter uses automatic ISO-TP flow control. Code clearing is limited to physical addresses 7E0 and 7E1.
