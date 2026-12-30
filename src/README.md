# DPF Monitor v0.17

- [main.cpp](main.cpp) uruchamia monitor na Waveshare i obsługuje zapis CSV.
- [core](core) zawiera dekodery odpowiedzi, harmonogram odczytów i historię regeneracji.
- [ble](ble) odpowiada za połączenie z adapterem OBD2.
- [s3](s3) obsługuje ekran, dotyk i panel Wi-Fi.

Aby zbudować program, uruchom w głównym katalogu projektu `pio run -e waveshare_s3_2`.
