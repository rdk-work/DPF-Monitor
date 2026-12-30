# Źródła i granice wniosków

## Sprzęt

- [Dokumentacja SKU 29667](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2), [zasoby](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2/Resources-And-Documents) i [Arduino](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2/Arduino). Producent opisuje prostokątny panel 240 × 320, ESP32-S3R8, flash 16 MB i PSRAM 8 MB.
- Porównano [schemat V1](https://files.waveshare.com/wiki/ESP32-S3-LCD-2/ESP32-S3-Touch-LCD-2-SchDoc.pdf) oraz [schemat V2](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2/ESP32-S3-Touch-LCD-2_V2.pdf). W V1 oznaczenia sieci przy tabeli GPIO wskazują wspólny LCD_RST / BOOT na IO0, TP_INT na IO46 i SD_CS na IO41. V2 dodaje m.in. TE i detekcję ładowania. Nie sterujemy TE, ładowaniem ani GPIO0. Fabryczne podświetlenie w przykładzie włącza poziom wysoki.
- W [archiwum producenta](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2/ESP32-S3-Touch-LCD-2-Demo.zip) sprawdzono źródła w `Arduino/examples/` z katalogów `01_factory`, `02_gfx_helloworld`, `07_lvgl_brightness`, `08_lvgl_example` oraz `Arduino/libraries/bsp_cst816/bsp_cst816.{h,cpp}`. Pobrano zakresy danych dla kodu i spisu plików. Archiwum bez numeru commitu. CRC32 pliku bsp_cst816.cpp wynosi 3033179328, pliku .h wynosi 1794808991. Przykłady ustawiają oba resety na −1. Przy obrocie 1 współrzędne ekranu to y i 239−x. Sprawdzono także [znaczenie rotacji w Arduino_GFX](https://github.com/moononournation/Arduino_GFX/blob/master/src/display/Arduino_ST7789.cpp). Własny sterownik używa SPI i Wire. Z tych materiałów wykorzystano tylko informacje techniczne, bez dystrybucji kodu producenta.

## Analiza repozytoriów

Podane rewizje sprawdzono w drzewach GitHub. Źródła odczytywano pod konkretnym SHA. Implementacja komunikacji, dekoderów i ekranów jest własna. Żadnego kodu, pliku graficznego, układu UI ani gotowego firmware poniższych projektów nie włączono do dystrybucji.

| Repozytorium i commit | Przejrzane pliki | Licencja i zastosowanie |
|---|---|---|
| [marius-coding/obd2_tool](https://github.com/marius-coding/obd2_tool/tree/ac403c51f2c9919003751e6afaa4b2c13ba76b77) | `docs/BLE_CONNECTION.md`, `driver/ble_connection.py`, `LICENSE` | BSD-3-Clause, test Vgate iCar Pro 4.0, nazwa i UUID, wybór funkcji po właściwościach GATT. |
| [erdemerciyas/ESP32-S3-OBD2](https://github.com/erdemerciyas/ESP32-S3-OBD2/tree/0c0d2aa218fe48d41a01df1b9dcdeb997dbc6649) | `main/obd/ble_obd.c`, `main/obd/elm327.c`, `LICENSE` | MIT, analiza FFF0, obsługi promptu i timeoutów. Inna płytka i panel 2,1″. Pominięto DTC i Wi-Fi. |
| [miskibin/obd2-dashboard](https://github.com/miskibin/obd2-dashboard/tree/1c9326f0e33949312b4240f793578f143e9dc602) | `docs/research-multibrand-extended-pids.md` §4, `app/src/main/java/com/miskibin/obd2dashboard/obd/VagPids.kt`, `…/ble/GattProfiles.kt` | Nie znaleziono pliku LICENSE w badanym drzewie. Dokument rozróżnia znak 114E i 114F. Kod używa signed dla 1ABE i 2609. Źródło hipotez, bez walidacji na CFFB. |
| [v-cu/dpf-load-monitor-wide](https://github.com/v-cu/dpf-load-monitor-wide/tree/f902045bfedbd54d6e3c7fa0d69ec55e868ed1a8) | `firmware/main/can_dpf.c`, `LICENSE.txt` | CC BY-NC-SA 4.0. Porównanie różnych interpretacji mas i rozdzielenia parametrów CAN. |
| [pashokitsme/vagcan](https://github.com/pashokitsme/vagcan/tree/81893f6c3d492ff670f7d0c9c7418cb46dfb4455) | `crates/uds/vag-uds-client/src/guard.rs`, `LICENSE` | PolyForm Noncommercial 1.0.0. Analiza ograniczania komend. Lokalna lista jest węższa. |
| [JMuffin/OBD2bridge](https://github.com/JMuffin/OBD2bridge/tree/ef3ea545bb87edb661aebeb0f3251ab9772aa600) | `obd2bridge_gps_webpanel.ino`, `LICENSE` | GPL-3.0. Porównanie filtrów odpowiedzi i buforowania BLE. |
| [yangosoft/dpf](https://github.com/yangosoft/dpf/tree/60e08356391be4d862cdbe53ef4862fd81cfc7e6) | `src/dpf.cpp` | Nie znaleziono licencji. Odczyt 114F z projektu CAGA nie rozstrzyga zachowania CFFB. |

## Hipotezy CFFB

Wspólne źródła dla czterech zapytań to specyfikacja użytkownika i [tabela Audi Q3](https://github.com/miskibin/obd2-dashboard/blob/1c9326f0e33949312b4240f793578f143e9dc602/docs/research-multibrand-extended-pids.md). Liczba bajtów dotyczy danych po odpowiedzi 62 i echu DID. Podane zakresy są zakresami kodowania. Nie są limitami filtra ani kryterium poprawności pomiaru.

| Zapytanie | Wielkość | Źródło szczegółowe | Bajty i porządek | Znak, skala i zakres | CFFB |
|---|---|---|---|---|---|
| 22114F | obliczona | tabela Q3, dodatkowo porównanie CAGA | 2 BE | U16 ÷ 100, 0…655,35 g. Równolegle S16 ÷ 100, −327,68…327,67 g | próbny, znak nierozstrzygnięty |
| 222609 | obliczona | Q3 oraz VagPids.kt | 2 BE | S16 ÷ 100, −327,68…327,67 g | próbny |
| 22114E | zmierzona | tabela Q3 | 2 BE | S16 ÷ 100, −327,68…327,67 g | próbny |
| 221ABE | zmierzona | Q3 oraz VagPids.kt | 2 BE | S16 ÷ 100, −327,68…327,67 g | próbny |

W Q3 dla 114E i 114F odnotowano zależność od sesji rozszerzonej. Firmware nie zmienia sesji. Odmowa lub brak odpowiedzi kończy pojedynczą próbę. Dla słów poniżej 0x8000 oba warianty 114F są numerycznie identyczne. Same niskie dodatnie odczyty nie rozstrzygają znaku. Przyjęty profil CAN 11 bitów, 500 kbit/s, 7E0 → 7E8 i dopasowanie BLE również wymagają sprawdzenia na egzemplarzu użytkownika.

## Komponenty w kompilacji

- [PlatformIO espressif32 6.9.0](https://github.com/platformio/platform-espressif32/tree/v6.9.0), Apache-2.0. [Arduino-ESP32 2.0.17](https://github.com/espressif/arduino-esp32/tree/2.0.17), pakiet 3.20017.241212+sha.dcc1105b, LGPL-2.1, komponenty ESP-IDF z odrębnymi notami. Wykorzystano m.in. SPI, Wire, Preferences i USB CDC. Kod projektu można ponownie skompilować i połączyć ze zmienionym frameworkiem.
- [NimBLE-Arduino 1.4.3](https://github.com/h2zero/NimBLE-Arduino/tree/1.4.3), Apache-2.0, biblioteka źródłowa z rejestru PlatformIO. Sprawdzono API w `src/NimBLEClient.h`, `NimBLEScan.h`, `NimBLERemoteCharacteristic.h`, `NimBLEAddress.h`. W katalogu `licenses` znajdują się oryginalne licencje tej biblioteki, jej części Apache NimBLE (z NOTICE), tinycrypt, Arduino-ESP32 i ESP-IDF.
- Własna tablica bitmap `src/s3/font.inc` powstała narzędziem `tools/Font.cs` z lokalnego DejaVu Sans Condensed Bold 2.37, plik `DejaVuSansCondensed-Bold.ttf`, SHA-256 `38098d0b8edd8430a0f53fb2831b5d36037563a998a620d3c87a4d7591766d20`. Copyright 2003 Bitstream, Inc., 2006 Tavmjong Bah. Zmiany DejaVu w domenie publicznej. Oryginalny tekst licencji z metadanych zawiera [licenses/DejaVu.txt](licenses/DejaVu.txt). Tablica jest dostarczona ze źródłami, odtwarzanie jej nie jest potrzebne do kompilacji.

## ADV 0.5

[SAE J1979-DA, tabela B118, strona 87](https://f30.bimmerpost.com/forums/attachment.php?attachmentid=1800282&d=1523076762#page=87) definiuje flagi PID 8B. Standard nie gwarantuje ich dostępności na CFFB. Użytkownik dopuścił 0180 i 018B w teście AUTO.
[ScanGauge dla Passata TDI SE 2015](https://www.scangauge.com/xgauge/dpf-regen-onoff-2015-vw-passat-tdi-se-2-0l-diesel/) wskazuje 229D63. Inny rocznik i brak walidacji na CFFB 2012. Zachowujemy surową odpowiedź bez przypisania bitu.

## ADV 0.7

Punktem odniesienia dla wczesnego alarmu jest [logika projektu v-cu](https://github.com/v-cu/dpf-load-monitor-wide/blob/main/firmware/main/ui_logic.c#L355-L418). Zasady potwierdzania spadku sadzy oraz alarmu zastępczego są eksperymentalne. Wyprowadzenia I2S i układ ES8311 według [dokumentacji M5Stack](https://docs.m5stack.com/en/core/Cardputer-Adv). Konfigurację rejestrów DAC sprawdzono w [M5Unified.inl](https://github.com/m5stack/M5Unified/blob/master/src/M5Unified.inl), funkcja _speaker_enabled_cb_cardputer_adv. Sygnały są lokalnymi tonami informacyjnymi.

## ADV 0.10

Olej, temperatura przy turbinie, dolot i napięcie według [v-cu/can_dpf.c](https://github.com/v-cu/dpf-load-monitor-wide/blob/main/firmware/main/can_dpf.c). MAP oraz atmosferyczne są hipotezą mapowania standardowych wartości 0B i 33 w zakresie F4xx. Brak potwierdzenia na CFFB. Używamy tylko usługi odczytu 22 i wcześniej uzgodnionych zapytań OBD. Aktualizacja lokalnej aplikacji wykorzystuje [ESP-IDF OTA](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html) i nie dotyczy ECU.
