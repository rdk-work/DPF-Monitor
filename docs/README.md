# Waveshare quick start

[Polish guide for v0.17](Waveshare-0.17.md) · [Photo from the Passat B7](passat-b7-dpf.jpg) · [Download v0.18](https://github.com/rdk-work/DPF-Monitor/releases/tag/v0.18)

## Installation

Use the Waveshare ESP32-S3-Touch-LCD-2 (29667, 16 MB flash). Check the file against the SHA-256 list in the release.

- **First USB installation** — Flash the FULL image at `0x0`. Back up your existing firmware first if you want to keep it.
- **Wi-Fi update** — While parked, open **Menu → Settings → Wi-Fi panel** (**Menu → Wi-Fi** on v0.17) and confirm. Connect to the network shown on the display, open http://192.168.4.1 and upload the APP file. Check the displayed hash before confirming. Keep the device powered throughout the update.

## Language and settings in v0.18

The display starts in Polish. Tap **Menu → Ustawienia → Język** to switch to English. Tap **Menu → Settings → Language** to switch back. The display and Wi-Fi dashboard share the same saved language. You can also change it under **Monitor settings** in the dashboard. Save any other edits before switching, as the page reloads.

Settings also contains the Wi-Fi panel, **Flashing screen** (**Miganie ekranu**) and demo mode.

| Menu | Polski | English |
|---|---|---|
| ![Menu](ws-menu.png) | ![Ustawienia](ws-settings.png) | ![Settings](en-settings.png) |

## In the car

Plug the Vgate iCar Pro 4.0 BLE into the OBD2 port. Disconnect other apps using the adapter. Switch on the ignition and power the display over USB. The monitor connects automatically. If it finds several adapters, select yours.

| Startup | Normal operation | Near threshold | Regeneration |
|---|---|---|---|
| ![Startup](ws-start.png) | ![Normal](ws-normal.png) | ![Near threshold](ws-near.png) | ![Regeneration](ws-burn.png) |

These are simulated readings. The screen turns red during [warm-up](ws-warm.png) or suspected regeneration. The monitor estimates regeneration from engine data. It can be wrong.

## Optional test logs

[CSV OFF](ws-log.png) means logging is disabled. Readings, alerts and the last 20 events still work. To help test the monitor, insert a FAT32 microSD card with the power off. Open the Wi-Fi dashboard while parked. Under **Ustawienia monitora**, choose **Logi testowe CSV**, save and return to monitoring. Choose **Wyłączony** after testing. You decide whether to share the files.
