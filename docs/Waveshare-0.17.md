[English quick start](README.md)

# DPF Monitor 0.17 • W FAZIE TESTÓW • Waveshare 29667 • Passat B7 CFFB

[Zdjęcia i podgląd ekranów](README.md)

## Start i panel Wi-Fi

Wersja 0.17 zachowuje inicjalizację ST7789 sprawdzoną na płytce z wersją 0.14. Po włączeniu pojawia się animacja wkładu filtra. Podświetlenie włącza się po przesłaniu pierwszej klatki. Przy dostępnym drugim buforze PSRAM wyświetlacz dostaje tylko zmienione pasy obrazu, a przesuwanie palcem ma dwie klatki pośrednie. Domyślne ustawienie 85% nadal włącza pełne podświetlenie jak w 0.14.

Na postoju otwórz Menu → Wi-Fi i potwierdź zatrzymanie pomiarów. Nazwa sieci jest stała dla płytki. Panel przy pierwszym uruchomieniu losuje osiem cyfr i zapisuje je w pamięci NVS. Wpisz cyfry z ekranu bez spacji. Po wyczyszczeniu NVS hasło zmieni się. Jeśli zapis NVS się nie uda, hasło jest tymczasowe. Telefon może zapamiętać sieć. Otwórz http://192.168.4.1 i po zakończeniu dotknij Wróć do pomiarów. Włączaj panel tylko na czas korzystania. Kod cyfrowy jest łatwiejszy do odgadnięcia niż wcześniejsze długie hasło. Zatwierdzanie OTA pozostaje na ekranie urządzenia.

Cztery przykłady użytkownika (dpf_boot_anim.c/.h oraz dpf_ui_v2.c/.h) posłużyły do przeniesienia animacji i układu na własny bufor RGB565. Nie trzeba instalować LVGL. Pionowy ekran 240 × 320, ST7789, CST816D i karta TF odpowiadają [dokumentacji producenta](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2). Używamy tylko zapytań odczytu do ECU. Bez kasowania błędów i wymuszania regeneracji.

| Start | Normalna praca | Blisko progu | Wypalanie |
|---|---|---|---|
| ![](ws-start.png) | ![](ws-normal.png) | ![](ws-near.png) | ![](ws-burn.png) |

Przesuwaj palcem poziomo, aby zmieniać ekrany DPF, szczegółów, silnika, wtrysków, historii i flag. Dotknięcie głównego ekranu otwiera menu. Na dole po lewej dotknij stanu SD, aby sprawdzić zapis. Siatka pokazuje procent obliczony z masy sadzy. Napięcie z pytajnikiem wymaga porównania z VCDS. Prognozę przeniesiono do historii, obok tempa przyrostu sadzy. Widok podczas wypalania używa nazwy WYPALANIE AKTYWNE, gdy rozpoznano rozgrzewanie i przekroczenie progu temperatury. Sam próg temperatury wyświetla WYPALANIE. Obie etykiety są wynikiem algorytmu.

Podglądy pochodzą z testów na komputerze.

## Pierwsze uruchomienie

1. Upewnij się, że masz ESP32-S3-Touch-LCD-2 SKU 29667 z 16 MB flash. Wgranie pełnego obrazu zastąpi fabryczny program, tablicę partycji i początkową zawartość flash. Jeśli chcesz zachować stan fabryczny, najpierw zrób kopię flash.
2. Podłącz płytkę przewodem USB do transmisji danych. W narzędziu do wgrywania binariów ESP32-S3 wybierz **jeden** plik [FULL](https://github.com/rdk-work/DPF-Monitor/releases/download/v0.17/dpf-0.17-waveshare-s3-2-full-0x0.bin) i adres **0x0**. Pozostaw ustawienia flash z obrazu. Jeżeli nie ma połączenia, przytrzymaj BOOT, naciśnij i zwolnij RESET, potem zwolnij BOOT i wybierz ponownie port. Po wgraniu naciśnij RESET.
3. Alternatywnie w głównym folderze projektu użyj PlatformIO. Polecenie `pio run -e waveshare_s3_2` buduje oba obrazy. Polecenie `pio run -e waveshare_s3_2 -t upload --upload-port COM7` kompiluje i wgrywa projekt. Podstaw port swojej płytki. W Windows na tym komputerze PlatformIO jest też dostępne pod `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"`.
4. Po uruchomieniu na stole sprawdź animację i jej pomijanie dotknięciem. Po około 3 s pojawi się filtr. Dotknij go, wybierz DEMO i potwierdź. Dotyk ekranu DEMO przywraca połączenie. Dane przykładowe nie są logowane. Sprawdź czy napisy są czytelne i dotyk odpowiada położeniu przycisków.
5. Jeśli chcesz włączyć logi, przy wyłączonym zasilaniu włóż kartę microSD FAT32 z wolnym miejscem. Monitor nie formatuje karty ani nie usuwa starych logów. Na początek używaj zasilania USB wyłączanego po zapłonie, żeby monitor uruchamiał się od nowa przy każdej jeździe. Nie podłączaj 12 V do USB ani pinów płytki.

## Pierwszy test w samochodzie

Rozłącz aplikacje telefonu korzystające z Vgate. Włącz zapłon i zasil monitor. Połączenie BLE rozpoczyna się już podczas animacji. Jeden pasujący adapter zostanie wybrany automatycznie przy pierwszym parowaniu. Przy kilku dotknij ekranu i wybierz odpowiedni adapter. Zmiana jest możliwa w menu Adapter BLE. W razie pauzy po 60 s bez odpowiedzi ECU dotknij ekranu głównego, aby wznowić. Praca przy zasilaniu stałym po wyłączeniu zapłonu wymaga sprawdzenia.

Po odczycie obrotów i płynu rusza strumień CFFB. Na ekranie pojawi się **CSV OFF**. Po włączeniu logów **SD gotowa** oznacza zamontowanie karty. **SD OK** oznacza udane przekazanie wiersza do zapisu. Dotknij tej etykiety, aby sprawdzić nazwę pliku, wiek zapisu i licznik. Po 30–60 s sprawdź ponownie, czy licznik rośnie. „Brak SD”, „Błąd SD” lub „Luki SD” wymagają kontroli. Ponowna próba montowania następuje co 15 s. Diagnoza działa także bez karty, pominiętych wierszy nie odzyskamy.

![Stan rejestratora](ws-log.png)

## Logi testowe

**Zapis logów na microSD jest domyślnie wyłączony (CSV OFF).** Aplikacja jest w fazie testów. Logi służą głównie twórcy do porównywania reakcji monitora z odczytami sterownika i dopracowania wykrywania regeneracji, zwłaszcza krótkich epizodów rozgrzewania.

Do codziennego korzystania z monitora nie trzeba ich włączać. Odczyty, alarmy i historia 20 zdarzeń działają bez CSV. Pliki pozostają na karcie. Monitor nie przesyła ich automatycznie do twórcy.

Aby pomóc w testach, na postoju otwórz **Menu → Wi-Fi**, połącz się z siecią monitora i przejdź do **http://192.168.4.1**. W sekcji **Ustawienia monitora → Zapis logów na microSD** wybierz **Logi testowe CSV**. Zapisz ustawienia i wróć do pomiarów. Tryb z pełnym RAW tworzy duże pliki. Po teście wybierz **Wyłączony** i zapisz ponownie. Monitor pamięta wybór po restarcie i zachowuje starsze pliki.

## Pliki po włączeniu zapisu

**Wszystkie pliki na karcie zostają, również najstarsze.** Nie ma automatycznego usuwania ani formatowania. Ograniczenie do 20 zdarzeń dotyczy tylko skróconej historii w pamięci urządzenia. Po błędzie zapisu sprawdź wolne miejsce na komputerze. Monitor próbuje ponownie zamontować kartę po 15 s i kontynuuje odczyty. Mogą wystąpić luki lub niepełny ostatni wiersz. Po błędzie powstaną nowe pliki.

| Plik na microSD | Zawartość |
|---|---|
| TRP_XXXXXXXX.csv | Jeden plik od włączenia monitora. Wiersz co 15 s, przy szacowanym napełnieniu od 80% co 5 s, przy czerwonym alarmie co 1 s, przez 5 minut po nim co 5 s. Zmiana alarmu wywołuje dodatkowy zapis. |
| REG_XXXXXXXX.csv | Nowy plik przy wejściu w czerwony alarm. Zawiera do 300 próbek z poprzednich 5 minut z PSRAM oraz kolejne próbki alarmu i okresu po nim. Nowy alarm otwiera kolejny plik. |
| ECU_XXXXXXXX.csv | Pierwsze odpowiedzi i zmiany surowych prób statusu, także odmowy. Dotyczy 0180, warunkowego 018B, 229D63 i grupy prób od 221AD4 do 221ACD z listy w profile.h. |
| DPF_XXXXXXXX.csv | Stare logi i opcjonalnie pełny zapis nowych odpowiedzi po wybraniu trybu z pełnym RAW w panelu Wi-Fi. Domyślnie wyłączony. |

Nazwy mają niezależne losowe końcówki. Czas ms jest liczony od startu urządzenia, start_ms odzwierciedla początek sesji CFFB na tej samej osi. W TRP i REG każdy PID ma własną kolumnę z ostatnią ważną próbką. Odczyty nie są równoczesne. Puste pole oznacza brak aktualnych danych. Ułamki zapisujemy z kropką, 0180, 018B i 229D63 jako HEX, dotryski w jednostkach surowych. Zapis co sekundę może powtórzyć wartość z wolniejszego kanału. Bez PSRAM zapis bieżący działa bez historii sprzed alarmu. Wyłączenie zasilania przerywa rejestrację. Przed wyjęciem karty zatrzymaj AUTO, odczekaj kilka sekund i odłącz zasilanie.

## Tempo pomiarów

Widok Silnik zwiększa priorytet RPM i danych silnika, Wtryski priorytet cylindrów, a ekran główny ciśnienia różnicowego. Monitor czeka na zakończenie odpowiedzi ELM. Minimalny odstęp w strumieniu to 100 ms. Błędy transmisji zwiększają odstęp do 500 ms, udane odpowiedzi go zmniejszają. Logi SD pokazują średnią liczbę zapytań na sekundę ze skończonego okna około 5 s. To łączna szybkość wszystkich kanałów. Faktyczne odstępy zależą od adaptera. Włącz pełny RAW na krótki test, porównaj odstępy ms dla 010C na poszczególnych ekranach i wyłącz RAW po teście.

## Odczyty

- EGT to temperatura przed filtrem. Od reg. pokazuje dystans od ostatniego resetu. Prognoza wymaga co najmniej 10 km obserwacji i dodatniego przyrostu sadzy. Kreska oznacza brak wartości. Domyślna skala wynosi 21,5 g dla 100%. Próg pomarańczowy wynosi 18 g.
- Czerwone ROZGRZEWANIE sygnalizuje wykryty dodatni dotrysk 2 przy dystansie większym od 0 km. WYPALANIE pojawia się po przekroczeniu 450°C bez zwłoki czasowej. Alarm temperatury wraca do stanu niskiego poniżej 400°C. Reset dystansu ma własny komunikat. Tło TAK/NIE przełącza pulsowanie. Filtr zachowuje kolor.
- Napisy są jednoznaczne, ale wynik pozostaje oceną algorytmu. Podwyższona temperatura może mieć inną przyczynę. W CSV sprawdzaj łącznie alarm_temp i alarm_dpf. TEMP_HIGH może wystąpić bez BURN? przy braku dotrysku. Flagi ECU pokazują eksperymentalne odczyty, w tym 229D63 i warunkowo 018B po odpowiedzi 0180. Bezpośredni status wypalania z ECU pozostaje niepotwierdzony.
- Historia przechowuje 20 zdarzeń w pamięci urządzenia. Zlicza średnie dla obserwowanych od początku cykli z resetem. Sam alarm temperatury nie wystarcza do zaliczenia cyklu. Przerwa w zasilaniu może pozostawić niepełne dane. Odczyty silnika i przypisania korekt cylindrów należy porównać z VCDS. Szczegóły protokołu, skal i logów opisano w [opisie źródeł](../SOURCES.md).

## Wi-Fi i aktualizacje

Na postoju wybierz Wi-Fi i potwierdź zatrzymanie pomiarów. Po restarcie połącz telefon z siecią i hasłem pokazanymi na ekranie. Otwórz http://192.168.4.1 w przeglądarce. Pobierz CSV, sprawdź wykresy lub zmień jasność i progi. Wróć do pomiarów przyciskiem na dole. W tym trybie BLE i zapis CSV są wyłączone. Brak obsługi głośnika w tym wydaniu.

Do OTA używaj wyłącznie [APP dla Waveshare](https://github.com/rdk-work/DPF-Monitor/releases/download/v0.17/dpf-0.17-waveshare-s3-2-app-0x10000.bin). Adres w nazwie dotyczy USB. W OTA nie wpisujesz adresu. Plik FULL służy do instalacji przez USB. Zapewnij ciągłe zasilanie. Aktualizacja wymaga zgodnej nieaktywnej partycji i zapisuje ją podczas przesyłania. Porównaj wszystkie 64 znaki [SHA-256](https://github.com/rdk-work/DPF-Monitor/releases/download/v0.17/SHA256SUMS-0.17.txt) przed zatwierdzeniem na ekranie. Anulowanie nie przełącza obrazu startowego. Suma kontrolna nie zastępuje podpisu. W razie problemu użyj pełnego obrazu przez USB.

## Testy na sprzęcie do wykonania

Po aktualizacji sprawdź, czy widzisz CSV OFF i czy na karcie nie pojawiają się nowe pliki. Następnie włącz logi testowe. Sprawdź orientację i kolory, dotyk w rogach, podświetlenie, zimny rozruch, ponowne połączenie BLE i trwałość logów po ponownym uruchomieniu. Porównaj pobrany CSV z kartą. Sprawdź zapis ustawień i osobno OTA na stole. Zarejestruj 2–3 naturalne regeneracje i zwykłą jazdę pod obciążeniem. Porównaj alerty i odczyty z VCDS. Bez wymuszania wypalania.

## Wynik testów na komputerze

PlatformIO espressif32 6.9.0, środowisko waveshare_s3_2, wynik SUCCESS.  [Układ obrazu](https://github.com/rdk-work/DPF-Monitor/releases/download/v0.17/layout-0.17.txt) oraz [SHA-256](https://github.com/rdk-work/DPF-Monitor/releases/download/v0.17/SHA256SUMS-0.17.txt) sprawdzone przez `python tests/images.py`.

Testy `python tests/run.py` z kompilatorem Zig przeszły. Sprawdzono także działanie alarmu temperatury przy wyłączonym zapisie. We wcześniejszych testach odtworzenie 14 775 wierszy CSV z sześciu plików dało 14 525 poprawnych odpowiedzi, 25 odmów, 192 NO DATA i 33 CAN ERROR. W jednym cyklu wcześniejszy alarm pojawił się 144,865 s przed przekroczeniem 450°C. Wynik dotyczy przesłanych danych. Płytka, ekran, karta, BLE i OTA wymagają sprawdzenia na urządzeniu.

## Próby harmonogramu

W trzyminutowej symulacji na komputerze uzyskano następujące odstępy RPM.

| Ekran | Łączne tempo | Średnio | Najdłuższy odstęp |
|---|---|---|---|
| Silnik | 10/s | 307 ms | 400 ms |
| Główny | 5/s | 810 ms | 1400 ms |
| Wtryski | 2/s | 1978 ms | 2000 ms |

Każdy wiersz ma inne tempo adaptera. To próby syntetyczne. Sprawdzono także zmianę częstotliwości logowania, obsługę obu formatów wykresów i brak poleceń kasowania plików SD w kodzie Waveshare.

Na karcie testowej zachowaj kopię wcześniejszego CSV i porównaj jego sumę po ponownym uruchomieniu. Na osobnej pełnej karcie sprawdź komunikat błędu i dalsze odświeżanie obrotów. Podczas naturalnej regeneracji sprawdź zakres czasowy REG i dopasuj zmiany ECU po polu ms. Podglądy w instrukcji wygenerowano na komputerze.
