# Waveshare quick start

[Polish guide for v0.17](Waveshare-0.17.md) · [Photo from the Passat B7](passat-b7-dpf.jpg) · [Download v0.31](https://github.com/rdk-work/DPF-Monitor/releases/tag/v0.31)

## Installation

Use the Waveshare ESP32-S3-Touch-LCD-2 (29667, 16 MB flash). Check the file against the SHA-256 list in the release.

- **First USB installation** — Flash the FULL image at `0x0`. Back up your existing firmware first if you want to keep it.
- **Wi-Fi update** — While parked, open **Menu → Settings → Wi-Fi panel** (**Menu → Wi-Fi** on v0.17) and confirm. Connect to the network shown on the display, open http://192.168.4.1 and upload the APP file. Check the displayed hash before confirming. Keep the device powered throughout the update.

## Language and settings in v0.31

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

## Combined fault scan (Waveshare 0.31 TEST)

Choose **Menu → Faults OBD + UDS → Scan faults**. The adapter uses 11-bit CAN at 500 kbit/s. Services 03, 07 and 0A use 7DF. The scanner separates 7E8–7EF replies and keeps stored, pending and permanent states distinct. Tap MIL for the engine freeze frame (DTC, RPM, coolant and load). UDS 19020D is attempted separately at 7E0 and 7E1. These addresses depend on the vehicle. N/D indicates a missing or unusable reply. A dash means the step has no result. Only a valid empty response gives zero. DPF readings depend on the engine ECU.

A scan saves DTC_LAST.csv for Wi-Fi and attempts a new SD report even with continuous logging disabled. The small bilingual code list is built in. Unmapped UDS codes are shown as raw hex.

To clear, park, switch the engine off and leave ignition on. Review the saved SD report. Select a code, tap Clear ECU and check the target and protocol before confirming. This requests clearing all applicable faults in the selected ECU. Freeze data may be lost and readiness reset. Permanent codes have no clear action. The scanner checks zero RPM and rescans after the response. A lost connection requires manual verification.

Engine shows DPF inlet temperature, load from PID 04 and boost in bar from (MAP kPa − BARO kPa) / 100 when both readings are available.

## Optional test logs

From Waveshare 0.28 onward, the monitor creates /DPF on microSD when logging or saving a scan. The Wi-Fi Files tab lists both new files in /DPF and existing logs in the root. A regular file named DPF prevents directory creation and is left untouched.

New files share a sequence number across REG, DPF, ECU, TRP and DTC. In the Wi-Fi dashboard, filter by type and select a file to download it, plot readings or preview a fault report. Numbered files appear newest first. Older files with random names appear at the end in no particular order.

[CSV OFF](ws-log.png) means logging is disabled. Readings, alerts and the last 20 events still work. To help test the monitor, insert a FAT32 microSD card with the power off. Open the Wi-Fi dashboard while parked. Under **Ustawienia monitora**, choose **Logi testowe CSV**, save and return to monitoring. Choose **Wyłączony** after testing. You decide whether to share the files.
