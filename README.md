# DPF Monitor • 2.0 TDI CFFB

Mały ekran do auta, który pomaga zauważyć wypalanie DPF przed zgaszeniem silnika. Po włączeniu sam łączy się z adapterem OBD2. Działa bez telefonu.

Na ekranie zobaczysz, ile sadzy jest w filtrze, jaką temperaturę mają spaliny i ile kilometrów minęło od ostatniego wypalania.

| Start | 🟢 Normalna praca | 🟠 Blisko progu | 🔴 Rozgrzewanie lub wypalanie |
|:---:|:---:|:---:|:---:|
| [![Start 0.17 TEST](docs/ws-start.png)](docs/ws-start.png) | [![Normalna praca, 32%](docs/ws-normal.png)](docs/ws-normal.png) | [![Blisko progu, 92%](docs/ws-near.png)](docs/ws-near.png) | [![Wypalanie, 98%](docs/ws-burn.png)](docs/ws-burn.png) |

*Przykładowe odczyty. Projekt jest w fazie testów, więc monitor może się pomylić przy wykrywaniu wypalania.*

**Czego potrzebujesz?** Ekranu Waveshare ESP32-S3-Touch-LCD-2 (29667) i adaptera Vgate iCar Pro 4.0 BLE.

Logi są domyślnie wyłączone. Możesz je włączyć przez Wi-Fi, jeśli chcesz pomóc mi dopracować aplikację.

[**Pobierz v0.17**](https://github.com/rdk-work/DPF-Monitor/releases/tag/v0.17) · [Jak wgrać i używać](docs/Waveshare-0.17.md) · [Źródła](SOURCES.md)
