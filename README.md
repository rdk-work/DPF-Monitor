# DPF Monitor • 2.0 TDI

A small dashboard display that helps you spot diesel particulate filter (DPF) regeneration before you switch off the engine. It connects to your OBD2 adapter automatically and works without a phone.

See the soot load, exhaust temperature and distance since the last regeneration at a glance.

| Startup | 🟢 Normal operation | 🟠 Near threshold | 🔴 Warming up or regenerating |
|:---:|:---:|:---:|:---:|
| [![Startup](docs/ws-start.png)](docs/ws-start.png) | [![Normal operation, 32%](docs/ws-normal.png)](docs/ws-normal.png) | [![Near threshold, 92%](docs/ws-near.png)](docs/ws-near.png) | [![Regeneration, 98%](docs/ws-burn.png)](docs/ws-burn.png) |

**Test firmware.** Regeneration detection is an estimate. Screenshots show simulated readings. Monitoring and scanning are read-only. Clearing faults requires separate confirmation.

## What’s new in v0.31

- Combined OBD-II and UDS scan with saved fault reports.
- Numbered logs in `/DPF`. The Wi-Fi dashboard shows file sizes, filters by type and previews reports.
- New charts for engine speed, coolant temperature, oil temperature and battery voltage.
- The SD gap warning clears after logging resumes. CSV logging uses no queue memory when disabled.

## Will it work in my car?

Tested on two vehicles. Available readings depend on the ECU.

- **2012 Volkswagen Passat B7** — 2.0 TDI, 140 PS (CFFB)
- **2015 Volkswagen Passat B8** — 2.0 TDI

<p align="center">
  <img src="docs/passat-b7-dpf.jpg" width="360" alt="DPF Monitor in the test Passat B7 showing normal operation at 28% and 132°C">
</p>

The same [CFFB engine](https://pohl-motoren.de/en/engines/cffb/) came in some versions of the VW Golf VI, Tiguan I, Passat CC, Sharan II, Audi A3 8P, Audi Q3 8U, Škoda Superb II and SEAT Alhambra II. I haven’t tested these cars. Check your engine code and ECU software version.

The VAG DPF app groups these engines together. This grouping alone does not confirm compatibility.

**CFFB · CFGC · CJCA · CJCB · CJCC · CJCD · CSHA · CLAB · CGLC · CGLB · CFGB · CAAC · CAAB**

If you try another engine, please [share your results](https://github.com/rdk-work/DPF-Monitor/issues). Include the car model, year, engine code and which readings worked.

## Hardware

| 2″ touchscreen | OBD2 adapter |
|:---:|:---:|
| [<img src="https://www.waveshare.com/media/catalog/product/cache/1/image/560x560/9df78eab33525d08d6e5fb8d27136e95/e/s/esp32-s3-touch-lcd-2-1.jpg" width="220" alt="Waveshare 29667 touchscreen">](https://www.waveshare.com/esp32-s3-touch-lcd-2.htm) | [<img src="https://vgatemall.com/u_file/fileUpload/2022-11/08/202211081824.jpg" width="220" alt="Vgate iCar Pro BLE 4.0 adapter">](https://vgatemall.com/products-detail/i-9?products=9) |
| [Waveshare ESP32-S3-Touch-LCD-2 (29667)](https://www.waveshare.com/esp32-s3-touch-lcd-2.htm) | [Vgate iCar Pro Bluetooth 4.0 (BLE)](https://vgatemall.com/products-detail/i-9?products=9) |

*Photos from Waveshare and Vgate. Click a photo to open the product page.*

CSV logging is off by default. If you’d like to help me improve regeneration detection, you can turn it on in the Wi-Fi dashboard. Logs stay on your microSD card unless you share them.

[**Download v0.31**](https://github.com/rdk-work/DPF-Monitor/releases/tag/v0.31) · [Quick start](docs/README.md) · [Polish guide for v0.17](docs/Waveshare-0.17.md) · [Sources](SOURCES.md)
