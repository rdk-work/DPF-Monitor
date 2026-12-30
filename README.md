# DPF Monitor • CFFB

> **Projekt w fazie testów · v0.16 Pre-release**  
> Wykrywanie wypalania jest eksperymentalne. Bezpośrednia flaga regeneracji z ECU nadal wymaga potwierdzenia. Monitor służy wyłącznie do odczytu.

[**Pobierz wydanie testowe v0.16**](https://github.com/rdk-work/DPF-Monitor/releases/tag/v0.16) · [Instalacja i obsługa](docs/Waveshare-0.16.md) · [Źródła i ograniczenia](SOURCES.md)

## Do czego służy DPF Monitor?

**DPF Monitor to osobny wyświetlacz do samochodu, który pomaga zauważyć, kiedy filtr cząstek stałych (DPF) zaczyna się rozgrzewać i kiedy może trwać wypalanie sadzy.** Powstał z myślą o kierowcach 2.0 TDI CFFB, szczególnie tych, którzy często jeżdżą na krótkich trasach. Pod koniec jazdy wystarczy spojrzeć na ekran, żeby sprawdzić, czy monitor wykrył oznaki regeneracji.

Po włączeniu zasilania monitor automatycznie szuka adaptera Vgate iCar Pro 4.0 w gnieździe OBD2 i łączy się z nim przez Bluetooth Low Energy. Pomiary i zapis na kartę działają bez telefonu. Program odczytuje dane ze sterownika silnika (ECU). Nie wymusza regeneracji, nie kasuje błędów i nie zmienia ustawień samochodu.

Profil rozwijamy dla **2.0 TDI CFFB**. Zgodność z innymi silnikami i wersjami sterownika wymaga osobnych testów.

## Ekrany monitora

| Ekran startowy | 🟢 Przed wypalaniem | 🔴 W trakcie wypalania |
|:---:|:---:|:---:|
| [![Start DPF Monitor 0.16 TEST](docs/ws-start.png)](docs/ws-start.png) | [![Normalna praca, 32%, 285°C](docs/ws-normal.png)](docs/ws-normal.png) | [![Wypalanie aktywne, 68%, 615°C](docs/ws-burn.png)](docs/ws-burn.png) |

Zrzuty z testów interfejsu v0.16 na ekranie 240 × 320 px. Wartości są przykładowe. Kliknij obraz, aby otworzyć go osobno.

## Jak czytać ekran DPF?

| Kolor i komunikat | Co wykrył monitor przy domyślnych ustawieniach |
|---|---|
| 🟢 Normalna praca | Obliczona masa sadzy jest poniżej progu ostrzegawczego i nie ma aktywnego alarmu. |
| 🟠 Blisko progu | Masa sadzy osiągnęła 18 g. To wczesne ostrzeżenie. Dokładny moment rozpoczęcia regeneracji zależy od sterownika. |
| 🔴 Rozgrzewanie | Monitor wykrył dodatkowy wtrysk paliwa (dotrysk 2) przy dystansie od ostatniej regeneracji większym od 0 km. Ekran może już pulsować na czerwono, zanim spaliny osiągną 450°C. |
| 🔴 Wypalanie | Temperatura spalin przed filtrem przekroczyła 450°C. Alarm temperatury ustępuje poniżej 400°C. Jeśli monitor rozpoznał też fazę rozgrzewania, pokazuje „Wypalanie aktywne”. |

**Co oznacza procent na ekranie?** Monitor przelicza obliczoną masę sadzy względem ustawionej skali. Domyślnie 21,5 g odpowiada 100%, więc 6,88 g daje 32%. Progi i skalę można zmienić w panelu Wi-Fi. Kreska oznacza brak aktualnego odczytu.

**Czy czerwony ekran zawsze oznacza regenerację?** Nie. Wysoka temperatura spalin i dotrysk mogą mieć inne przyczyny. Wersja 0.16 ocenia przebieg procesu na podstawie tych sygnałów. Bezpośredni status regeneracji z ECU nadal sprawdzamy.

## Co można sprawdzić podczas jazdy i po niej?

- **Szczegóły DPF** pokazują obliczoną i zmierzoną masę sadzy, temperatury spalin przed i za filtrem, różnicę ciśnień, ilość popiołu oraz czas i dystans od ostatniej regeneracji.
- **Silnik i wtryski** pozwalają śledzić obroty i temperaturę płynu chłodzącego oraz porównać korekty czterech cylindrów. Monitor częściej odpytuje ECU o dane widoczne na wybranym ekranie. Przypisanie korekt i odczyty oznaczone znakiem zapytania wymagają porównania z VCDS.
- **Historia** przechowuje 20 ostatnich zdarzeń. Pokazuje średni odstęp między regeneracjami i średni czas ich trwania dla pełnych obserwacji z resetem dystansu. Krótki epizod rozgrzewania lub utrata połączenia nie trafiają do tych średnich. Na podstawie tempa przyrostu sadzy monitor szacuje też dystans do osiągnięcia ustawionej skali 100%.
- **Panel Wi-Fi** umożliwia na postoju pobieranie plików CSV, przeglądanie wykresów, zmianę jasności i progów oraz aktualizację oprogramowania. Na czas pracy panelu monitor wstrzymuje pomiary i zapis.

### Jak przeanalizować krótki alarm?

Jeśli czerwony ekran pojawił się tylko na chwilę, po jeździe otwórz plik **REG** z karty microSD. Porównaj temperaturę przed filtrem, masę sadzy i dystans od ostatniej regeneracji. Sprawdź, czy po wzroście temperatury sadza zaczęła spadać i czy licznik kilometrów się wyzerował. Przy dostępnym buforze plik obejmuje też do 5 minut przed alarmem.

Podczas zwykłej jazdy monitor zapisuje dane co 15 s, od 80% skali co 5 s, a przy czerwonym alarmie co sekundę. Przez 5 minut po alarmie zapisuje co 5 s. Zmiany badanych flag ECU trafiają do osobnego pliku. **Starsze pliki na karcie pozostają zachowane** niezależnie od limitu 20 zdarzeń w historii urządzenia.

## Sprzęt i instalacja

Waveshare ESP32-S3-Touch-LCD-2 (29667, 16 MB flash), Vgate iCar Pro 4.0 BLE i opcjonalna karta microSD FAT32.

- Przy pierwszym wgraniu przez USB użyj **FULL** pod adresem **0x0**. Zastąpi to dotychczasowe oprogramowanie.
- Do aktualizacji przez panel Wi-Fi użyj **APP**. Porównaj SHA-256 z plikiem sum w wydaniu.

### Kompilacja i testy

W katalogu projektu uruchom polecenia z zainstalowanymi PlatformIO, Pythonem 3 i kompilatorem C++17.

    pio run -e waveshare_s3_2
    python tests/images.py
    python tests/run.py

Kod dla Cardputera ADV jest dostępny w osobnym środowisku PlatformIO **adv**. Obrazy w wydaniu v0.16 pasują wyłącznie do Waveshare.

W zgłoszeniach podaj wersję programu, model adaptera, kod silnika i objawy. Przed udostępnieniem fragmentów logów usuń identyfikatory pojazdu i urządzeń.
