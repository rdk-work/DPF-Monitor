# DPF Monitor • 2.0 TDI CFFB

Mały ekran do auta, który pomaga zauważyć wypalanie DPF przed zgaszeniem silnika. Po włączeniu sam łączy się z adapterem OBD2. Działa bez telefonu.

Na ekranie zobaczysz, ile sadzy jest w filtrze, jaką temperaturę mają spaliny i ile kilometrów minęło od ostatniego wypalania.

| Start | 🟢 Normalna praca | 🟠 Blisko progu | 🔴 Rozgrzewanie lub wypalanie |
|:---:|:---:|:---:|:---:|
| [![Start 0.17 TEST](docs/ws-start.png)](docs/ws-start.png) | [![Normalna praca, 32%](docs/ws-normal.png)](docs/ws-normal.png) | [![Blisko progu, 92%](docs/ws-near.png)](docs/ws-near.png) | [![Wypalanie, 98%](docs/ws-burn.png)](docs/ws-burn.png) |

*Przykładowe odczyty. Projekt jest w fazie testów, więc monitor może się pomylić przy wykrywaniu wypalania.*

## W jakich autach może działać?

**Testuję monitor w Volkswagenie Passacie B7 z 2012 roku, 2.0 TDI 140 KM (CFFB).**

Jeśli masz ten sam silnik **CFFB**, monitor może działać także u Ciebie. Ten silnik montowano m.in. w takich autach jak VW Golf VI, Tiguan I, Passat CC, Sharan II, Audi A3 8P, Audi Q3 8U, Škoda Superb II i SEAT Alhambra II. [Lista modeli z CFFB](https://pohl-motoren.de/en/engines/cffb/)

W tych autach jeszcze go nie testowałem. Sprawdź kod silnika, bo samo „2.0 TDI” nie wystarczy. Odczyty zależą też od wersji sterownika.

**Inne silniki do sprawdzenia**

W aplikacji VAG DPF w tej samej grupie są wymienione kody

**CFFB · CFGC · CJCA · CJCB · CJCC · CJCD · CSHA · CLAB · CGLC · CGLB · CFGB · CAAC · CAAB**

Z tej grupy nasz monitor był testowany tylko na **CFFB**. Jeśli sprawdzisz go na innym silniku, daj znać w [Issues](https://github.com/rdk-work/DPF-Monitor/issues), jakie masz auto, rocznik, kod silnika i które odczyty działają.

**Poza tą grupą** w **Golfie VII 1.6 TDI CLHA** może działać odczyt obliczonej masy sadzy. [Użytkownik TDIClub](https://forums.tdiclub.com/index.php?threads/reading-soot-level-with-torque.464119/page-4#post-5561111) odczytał ją tym samym kodem, ale do popiołu użył innego. Pozostałe wskazania i alarmy wymagają sprawdzenia.

## Sprzęt użyty w projekcie

| Ekran dotykowy 2″ | Adapter OBD2 |
|:---:|:---:|
| [<img src="https://www.waveshare.com/media/catalog/product/cache/1/image/560x560/9df78eab33525d08d6e5fb8d27136e95/e/s/esp32-s3-touch-lcd-2-1.jpg" width="220" alt="Ekran Waveshare 29667">](https://www.waveshare.com/esp32-s3-touch-lcd-2.htm) | [<img src="https://vgatemall.com/u_file/fileUpload/2022-11/08/202211081824.jpg" width="220" alt="Adapter Vgate iCar Pro BLE 4.0">](https://vgatemall.com/products-detail/i-9?products=9) |
| [Waveshare ESP32-S3-Touch-LCD-2 (29667)](https://www.waveshare.com/esp32-s3-touch-lcd-2.htm) | [Vgate iCar Pro Bluetooth 4.0 (BLE)](https://vgatemall.com/products-detail/i-9?products=9) |

*Zdjęcia producentów. Kliknij zdjęcie, żeby zobaczyć dany model.*

Logi są domyślnie wyłączone. Możesz je włączyć przez Wi-Fi, jeśli chcesz pomóc mi dopracować aplikację.

[**Pobierz v0.17**](https://github.com/rdk-work/DPF-Monitor/releases/tag/v0.17) · [Jak wgrać i używać](docs/Waveshare-0.17.md) · [Źródła](SOURCES.md)
