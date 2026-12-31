# DPF Monitor v0.18

- [main.cpp](main.cpp) starts the Waveshare monitor and handles optional CSV logging.
- [core](core) schedules queries, decodes responses and tracks regeneration history.
- [ble](ble) connects to the OBD2 adapter.
- [s3](s3) handles the touchscreen and Wi-Fi dashboard.

Run `pio run -e waveshare_s3_2` from the project root to build the firmware.
