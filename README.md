# DPF Monitor • CFFB

> **Projekt w fazie testów · v0.16 Pre-release**  
> Wykrywanie wypalania jest eksperymentalne. Bezpośrednia flaga regeneracji z ECU nadal wymaga potwierdzenia. Monitor służy wyłącznie do odczytu.

[**Pobierz wydanie testowe v0.16**](https://github.com/rdk-work/DPF-Monitor/releases/tag/v0.16) · [Instalacja i obsługa](docs/Waveshare-0.16.md) · [Źródła i ograniczenia](SOURCES.md)

Monitor pokazuje masę sadzy, temperatury spalin, różnicę ciśnień oraz dystans od ostatniej regeneracji. Profil jest rozwijany dla silnika 2.0 TDI CFFB. Zgodność z innymi sterownikami wymaga osobnych testów.

## Ekrany monitora

| Ekran startowy | 🟢 Przed wypalaniem | 🔴 W trakcie wypalania |
|:---:|:---:|:---:|
| [![Start DPF Monitor 0.16 TEST](docs/ws-start.png)](docs/ws-start.png) | [![Normalna praca, 32%, 285°C](docs/ws-normal.png)](docs/ws-normal.png) | [![Wypalanie aktywne, 68%, 615°C](docs/ws-burn.png)](docs/ws-burn.png) |

Zrzuty z testów interfejsu v0.16 na ekranie 240 × 320 px. Wartości są przykładowe. Kliknij obraz, aby otworzyć go osobno.

### Sprzęt i instalacja

Waveshare ESP32-S3-Touch-LCD-2 (29667, 16 MB flash), Vgate iCar Pro 4.0 BLE i opcjonalna karta microSD FAT32.

- Przy pierwszym wgraniu przez USB użyj **FULL** pod adresem **0x0**. Zastąpi to dotychczasowe oprogramowanie.
- Do aktualizacji przez panel Wi-Fi użyj **APP**. Porównaj SHA-256 z plikiem sum w wydaniu.

### Co sprawdzamy w 0.16

- Automatyczne połączenie BLE i priorytet pomiarów zależny od ekranu.
- Rozgrzewanie na podstawie dotrysku i dystansu oraz alarm temperatury powyżej 450°C. Oba sygnały mogą mieć inne przyczyny.
- Rejestrację jazdy, zmian odpowiedzi ECU i przebiegu alarmów z buforem do 5 minut. Program zachowuje starsze pliki na karcie.
- Panel Wi-Fi z wykresami, ustawieniami i aktualizacją OTA.

### Kompilacja i testy

W katalogu projektu uruchom polecenia z zainstalowanymi PlatformIO, Pythonem 3 i kompilatorem C++17.

    pio run -e waveshare_s3_2
    python tests/images.py
    python tests/run.py

Kod dla Cardputera ADV jest dostępny w osobnym środowisku PlatformIO **adv**. Obrazy w wydaniu v0.16 pasują wyłącznie do Waveshare.

W zgłoszeniach podaj wersję programu, model adaptera, kod silnika i objawy. Przed udostępnieniem fragmentów logów usuń identyfikatory pojazdu i urządzeń.
