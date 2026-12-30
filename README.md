# DPF Monitor • CFFB

> **Projekt w fazie testów · v0.17 Pre-release**  
> Wykrywanie wypalania jest eksperymentalne. Bezpośrednia flaga regeneracji z ECU nadal wymaga potwierdzenia. Monitor służy wyłącznie do odczytu.

[**Pobierz wydanie testowe v0.17**](https://github.com/rdk-work/DPF-Monitor/releases/tag/v0.17) · [Instalacja i obsługa](docs/Waveshare-0.17.md) · [Źródła i ograniczenia](SOURCES.md)

## Do czego służy DPF Monitor?

**DPF Monitor to osobny wyświetlacz do samochodu, który pomaga zauważyć, kiedy filtr cząstek stałych (DPF) zaczyna się rozgrzewać i kiedy może trwać wypalanie sadzy.** Powstał z myślą o kierowcach 2.0 TDI CFFB, szczególnie tych, którzy często jeżdżą na krótkich trasach. Pod koniec jazdy wystarczy spojrzeć na ekran, żeby sprawdzić, czy monitor wykrył oznaki regeneracji.

Po włączeniu zasilania monitor automatycznie szuka adaptera Vgate iCar Pro 4.0 w gnieździe OBD2 i łączy się z nim przez Bluetooth Low Energy. Do codziennych pomiarów wystarczy monitor i adapter. Telefon i karta microSD są opcjonalne. Program odczytuje dane ze sterownika silnika (ECU). Nie wymusza regeneracji, nie kasuje błędów i nie zmienia ustawień samochodu.

Profil rozwijamy dla **2.0 TDI CFFB**. Zgodność z innymi silnikami i wersjami sterownika wymaga osobnych testów.

## Ekrany monitora

| Start | 🟢 Normalna praca | 🟠 Blisko progu | 🔴 Wypalanie |
|:---:|:---:|:---:|:---:|
| [![Start 0.17 TEST](docs/ws-start.png)](docs/ws-start.png) | [![Normalna praca, 32%](docs/ws-normal.png)](docs/ws-normal.png) | [![Blisko progu, 92%](docs/ws-near.png)](docs/ws-near.png) | [![Wypalanie, 98%](docs/ws-burn.png)](docs/ws-burn.png) |

Zrzuty z symulacji interfejsu v0.17. **32%, 92% i 98% to przykładowe odczyty.** Sterownik może rozpocząć regenerację przy innym poziomie sadzy. Kliknij obraz, aby go powiększyć.

## Jak czytać ekran DPF?

| Kolor i komunikat | Co wykrył monitor przy domyślnych ustawieniach |
|---|---|
| 🟢 Normalna praca | Obliczona masa sadzy jest poniżej progu ostrzegawczego i nie ma aktywnego alarmu. |
| 🟠 Blisko progu | Masa sadzy osiągnęła 18 g. To wczesne ostrzeżenie. Dokładny moment rozpoczęcia regeneracji zależy od sterownika. |
| 🔴 Rozgrzewanie | Monitor wykrył dodatkowy wtrysk paliwa (dotrysk 2) przy dystansie od ostatniej regeneracji większym od 0 km. Ekran może już pulsować na czerwono, zanim spaliny osiągną 450°C. |
| 🔴 Wypalanie | Temperatura spalin przed filtrem przekroczyła 450°C. Alarm temperatury ustępuje poniżej 400°C. Jeśli monitor rozpoznał też fazę rozgrzewania, pokazuje „Wypalanie aktywne”. |

**Co oznacza procent na ekranie?** Monitor przelicza obliczoną masę sadzy względem ustawionej skali. Domyślnie 21,5 g odpowiada 100%, więc 6,88 g daje 32%. Progi i skalę można zmienić w panelu Wi-Fi. Kreska oznacza brak aktualnego odczytu.

**Czy czerwony ekran zawsze oznacza regenerację?** Nie. Wysoka temperatura spalin i dotrysk mogą mieć inne przyczyny. Wersja 0.17 ocenia przebieg procesu na podstawie tych sygnałów. Bezpośredni status regeneracji z ECU nadal sprawdzamy.

## Co można sprawdzić podczas jazdy i po niej?

- **Szczegóły DPF** pokazują obliczoną i zmierzoną masę sadzy, temperatury spalin przed i za filtrem, różnicę ciśnień, ilość popiołu oraz czas i dystans od ostatniej regeneracji.
- **Silnik i wtryski** pozwalają śledzić obroty i temperaturę płynu chłodzącego oraz porównać korekty czterech cylindrów. Monitor częściej odpytuje ECU o dane widoczne na wybranym ekranie. Przypisanie korekt i odczyty oznaczone znakiem zapytania wymagają porównania z VCDS.
- **Historia** przechowuje 20 ostatnich zdarzeń. Pokazuje średni odstęp między regeneracjami i średni czas ich trwania dla pełnych obserwacji z resetem dystansu. Krótki epizod rozgrzewania lub utrata połączenia nie trafiają do tych średnich. Na podstawie tempa przyrostu sadzy monitor szacuje też dystans do osiągnięcia ustawionej skali 100%.
- **Panel Wi-Fi** umożliwia na postoju pobieranie plików CSV, przeglądanie wykresów, zmianę jasności i progów oraz aktualizację oprogramowania. Na czas pracy panelu monitor wstrzymuje pomiary i zapis.

## Logi testowe

**Zapis logów na microSD jest domyślnie wyłączony (CSV OFF).** Aplikacja jest w fazie testów. Logi służą głównie twórcy do porównywania reakcji monitora z odczytami sterownika i dopracowania wykrywania regeneracji, zwłaszcza krótkich epizodów rozgrzewania.

Do codziennego korzystania z monitora nie trzeba ich włączać. Odczyty, alarmy i historia 20 zdarzeń działają bez CSV. Pliki pozostają na karcie. Monitor nie przesyła ich automatycznie do twórcy.

Aby pomóc w testach, na postoju otwórz **Menu → Wi-Fi**, połącz się z siecią monitora i przejdź do **http://192.168.4.1**. W sekcji **Ustawienia monitora → Zapis logów na microSD** wybierz **Logi testowe CSV**. Zapisz ustawienia i wróć do pomiarów. Tryb z pełnym RAW tworzy duże pliki. Po teście wybierz **Wyłączony** i zapisz ponownie. Monitor pamięta wybór po restarcie i zachowuje starsze pliki.

### Jak przeanalizować krótki alarm po włączeniu zapisu?

Jeśli czerwony ekran pojawił się tylko na chwilę, po jeździe otwórz plik **REG** z karty microSD. Porównaj temperaturę przed filtrem, masę sadzy i dystans od ostatniej regeneracji. Sprawdź, czy po wzroście temperatury sadza zaczęła spadać i czy licznik kilometrów się wyzerował. Przy dostępnym buforze plik obejmuje też do 5 minut przed alarmem.

Po włączeniu logów monitor podczas zwykłej jazdy zapisuje dane co 15 s, od 80% skali co 5 s, a przy czerwonym alarmie co sekundę. Przez 5 minut po alarmie zapisuje co 5 s. Zmiany badanych flag ECU trafiają do osobnego pliku. **Starsze pliki na karcie pozostają zachowane** niezależnie od limitu 20 zdarzeń w historii urządzenia.

## Sprzęt i instalacja

Waveshare ESP32-S3-Touch-LCD-2 (29667, 16 MB flash), Vgate iCar Pro 4.0 BLE i opcjonalna karta microSD FAT32.

- Przy pierwszym wgraniu przez USB użyj **FULL** pod adresem **0x0**. Zastąpi to dotychczasowe oprogramowanie.
- Do aktualizacji przez panel Wi-Fi użyj **APP**. Porównaj SHA-256 z plikiem sum w wydaniu.

### Kompilacja i testy

W katalogu projektu uruchom polecenia z zainstalowanymi PlatformIO, Pythonem 3 i kompilatorem C++17.

    pio run -e waveshare_s3_2
    python tests/images.py
    python tests/run.py

Pliki BIN z tego wydania są przeznaczone wyłącznie dla Waveshare 29667.

W zgłoszeniach podaj wersję programu, model adaptera, kod silnika i objawy. Przed udostępnieniem fragmentów logów usuń identyfikatory pojazdu i urządzeń.
