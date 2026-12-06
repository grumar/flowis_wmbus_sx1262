# FLOWIS+ na LilyGO TTGO LoRa32 V2.1 (SX1276)

Port warstwy radia z Wio-SX1262 na płytkę **LilyGO TTGO LoRa32 V2.1 (T3 v1.6 / v1.6.1, 868 MHz)**,
razem z ustaleniami, które do niego doprowadziły. Branch: `lilygo-sx1276`.

---

## 1. Docelowa nakładka

| pole z tabliczki | wartość | wniosek |
|---|---|---|
| etykieta | **FLOWIS+ moduł radiowy**, ECO | generacja z własnym protokołem (nie „Flow Meters PRO” / OMS) |
| firmware | **v24.8.00**, produkcja 6/2023 | rodzina v24.x, ta sama co w rtl_433 #2317 |
| numer | **240603972** | 32-bit ID nadawane w ramce, little-endian: `44 53 57 0E` |
| wodomierz | Apator, Q3 2,5, MFS-ECO | — |

- README upstream podaje numery „2401…2405”, ale to tylko opis. W kodzie **nie ma filtra po zakresie**:
  parser bierze 4 bajty ID z ramki. Numer `2406…` to najpewniej nowsza partia tej samej rodziny.
- Protokół FLOWIS+: FSK 100 kbps, dewiacja ~50 kHz, **868,00 MHz** (zmierzono 868,01), preambuła `AA…`,
  sync `D391 D391`, potem `L | typ | ID(4, LE) | … | CRC-16 (0x8005, init 0xFFFF, BE)`. **Bez szyfrowania**,
  więc klucz AES jest niepotrzebny.
- Typ 1 (L = 0x12, 21 bajtów z CRC) niesie licznik w litrach: `b[11..13]` LE. Typ 2 (L ≥ 0x13) ma
  zużycie miesięczne i trafia tylko na listę telegramów.

Źródła: rtl_433 `src/devices/flowis.c` (dekoder 237) i issue merbanan/rtl_433#2317.

## 2. Dlaczego OpenMQTTGateway nic nie odebrał

OMG korzysta z biblioteki **rtl_433_ESP**. Ma ona dekoder Flowis (nr 57 w buildzie FSK), ale na tym
nadajniku nie zadziała:

1. **Prędkość.** rtl_433_ESP ustawia SX127x w trybie **ciągłym** (~17,24 kbps) i mierzy szerokość
   impulsów na pinie danych przerwaniami ESP32. FLOWIS+ nadaje 100 kbps, czyli **10 µs na bit**:
   za krótko na pomiar w przerwaniach, a filtr radia też jest ustawiony pod wolniejsze sygnały.
2. **Częstotliwość.** Domyślny build OMG dla LilyGO słucha na 433,92 MHz, trzeba ręcznie przestawić
   na 868,00.
3. **Modulacja.** Dekodery FSK są aktywne tylko w buildzie z `OOK_MODULATION=false`.

Punkty 2 i 3 da się ustawić, ale punkt 1 i tak blokuje odbiór. Potrzebny jest **tryb pakietowy**:
radio samo wyszukuje sync `D391D391` i oddaje gotowe bajty. Tak robi ten szkic.

## 3. Co zmieniono względem SX1262

| element | Wio-SX1262 (upstream) | SX1276 (LilyGO) | powód |
|---|---|---|---|
| klasa RadioLib | `SX1262` | `SX1276` | inny układ |
| piny | NSS 41, DIO1 39, RST 42, BUSY 40, SPI 7/8/9 | **NSS 18, DIO0 26, RST 23, DIO1 33, DIO2 32, SPI 5/19/27** | `variants/ttgo-lora32-v21new/pins_arduino.h` |
| TCXO / RXEN | DIO3 1,8 V / GPIO38 | **brak** | LilyGO ma kwarc, przełącznik antenowy steruje się sam |
| RxBw | 312 kHz (SX126x: obustronne) | **166,7 kHz (SX127x: jednostronne ≈ 333 kHz)** | to samo okno; SX127x przyjmuje maks. 250 |
| długość przechwycenia | 64 B (FLOWIS), 255 B (wM-Bus) | **64 B** | FIFO SX127x w FSK ma dokładnie 64 B |
| profil wM-Bus | tak (auto/flowis/wmbus) | **nie**, tylko FLOWIS+ | T1 wymaga 255 B; bez doładowywania FIFO się nie zmieści |
| kalibracja obrazu | `calibrateImage(868.95)` | **ręczna** (`RegImageCal.ImageCalStart`) po `setFrequency` | po resecie SX127x kalibruje się dla 434 MHz |
| RSSI | `RssiSync` zatrzaśnięte przy syncu | **DIO2 = SyncAddress → przerwanie → zadanie FreeRTOS czyta RegRssiValue** | SX127x w FSK nie zatrzaskuje RSSI pakietu, a po 64 B kanał jest już cichy |

Wybór płytki jest automatyczny: build dla płytki „TTGO LoRa32-OLED”, rewizja „TTGO LoRa32 V2.1 (1.6.1)”,
definiuje `ARDUINO_TTGO_LoRa32_v21new`, a `wmbus_sx1262.h` przełącza się wtedy na SX1276. Można to też
wymusić przez `-DFLOWIS_RADIO_SX1276`. Build dla XIAO ESP32-S3 działa bez zmian.

Dekoder ramki, MQTT discovery, web UI, `/meters`, NTFY i OTA pozostały takie same. Na SX1276 lista
„Tryb radia” ma tylko FLOWIS+, a zapisany tryb `auto`/`wmbus` jest ignorowany.

## 4. Testy

- `test/test.cpp`: oryginalny test SX1262 (68/68 po dodaniu testów FLOWIS z `flowis_extra_tests.h`).
- `test/test_sx1276.cpp`: nowy test, 47/47. Sprawdza konfigurację radia (100 kbps, 50 kHz, 868,00 MHz,
  RxBw/AFC 166,7, sync, 64 B, CRC off, kalibracja obrazu po `setFrequency`), mapowanie DIO0/DIO2,
  przerwanie GPIO32 i zadanie RSSI, prawdziwe ramki z rtl_433 #2317, Twój numer 240603972,
  RSSI z chwili syncu wraz z fallbackiem oraz 5000 przechwyceń szumu (żadne nie zostało przyjęte).

```
cd test
g++ -std=c++17 -I stubs -Wall test_sx1276.cpp -o /tmp/sx1276_test -lcrypto && /tmp/sx1276_test
```

Na macOS zamiast OpenSSL użyty zostanie CommonCrypto (flaga `-lcrypto` nie jest potrzebna).

GitHub Actions (`.github/workflows/build.yml`) przy każdym pushu uruchamia oba testy i kompiluje obie
płytki (esp32 3.3.10, RadioLib 7.7.1). Binarki są w artefaktach runu.

## 5. Wgranie

### Z gotowej binarki (bez Arduino IDE)

1. **Wydanie:** zakładka **Releases** → najnowsze `vX.Y.Z` → pliki `flowis-lilygo-sx1276-vX.Y.Z.*`.
   **Build testowy z brancha:** Actions → run → artefakt `flowis-lilygo-sx1276-X.Y.Z-g<sha>`.
   Wersja w nazwie pliku to ta sama, którą płytka pokaże w logu, web UI i HA (zob. RELEASING.md).
2. **`….merged.bin`** zawiera bootloader, tablicę partycji i aplikację w jednym pliku. Jeśli zapis
   przez WebSerial sprawia problemy, wgraj trzy osobne pliki (o tym niżej).
3. Wgraj od adresu **0x0**:
   - przeglądarka (Chrome/Edge): https://espressif.github.io/esptool-js/ → Connect → Flash Address `0x0`
     → wybierz plik → Program;
   - albo `esptool.py --chip esp32 --port /dev/ttyACM0 write_flash 0x0 flowis_wmbus_sx1262.ino.merged.bin`
     (w Windows port `COMx`).
4. Jeśli nie chce się połączyć, przytrzymaj BOOT (IO0) podczas podłączania USB.
5. **Mostek CH9102 (USB `1a86:55d4`, jest na T3 V1.6.1)** potrafi zgubić dane przy 921 600 bodów
   (objaw: `Failed to leave compressed flash mode … status 196` = 0xC4). Wtedy ustaw **115200**,
   zrób **Erase Flash** i wgraj trzy pliki: `….bootloader.bin` → `0x1000`, `….partitions.bin` → `0x8000`,
   `….app.bin` → `0x10000`.
6. **Aktualizacja przez OTA:** plik `….app.bin`.

### Partycje: dlaczego „Minimal SPIFFS”

ESP32 na LilyGO ma 4 MB flash. Domyślny układ z OTA daje 2 × 1,25 MB (1 310 720 B) na aplikację,
a szkic zajmuje **1 363 238 B (104 %)**. Większość tego to WiFi, WebServer, HTTPClient z TLS dla NTFY,
ArduinoOTA i WiFiManager. Build z CI używa więc układu **min_spiffs**:

| partycja | rozmiar | po co |
|---|---|---|
| app0 / app1 | 2 × 1 920 kB | aplikacja + OTA (zapas ~560 kB) |
| spiffs (LittleFS) | 128 kB | `config.json` (kilkaset bajtów) |
| nvs / otadata / coredump | 20 / 8 / 64 kB | bez zmian |

Plik `merged.bin` zawiera już tę tablicę partycji. Przy pierwszym starcie LittleFS sam się sformatuje
(`LittleFS.begin(true)`).

### Z Arduino IDE

Płytka „TTGO LoRa32-OLED” nie ma w IDE menu partycji, dlatego są dwie drogi:

- **arduino-cli** (najprościej, dokładnie jak CI):
  ```
  arduino-cli compile --fqbn esp32:esp32:ttgo-lora32:Revision=TTGO_LoRa32_v21new \
    --build-property build.partitions=min_spiffs --build-property upload.maximum_size=1966080 \
    --upload -p /dev/ttyACM0 flowis_wmbus_sx1262
  ```
- **Arduino IDE**: płytka **ESP32 Dev Module**, Partition Scheme **Minimal SPIFFS (1.9MB APP with OTA)**,
  i w `wmbus_sx1262.h` odkomentuj `#define FLOWIS_RADIO_SX1276`. Piny SX1276 są wpisane w kodzie,
  więc wariant płytki nie ma znaczenia.

Biblioteki: RadioLib 7.7.1, WiFiManager, PubSubClient, ArduinoJson v7, Crypto. Kolejne wgrania przez OTA,
tak jak w README (hasło OTA w web UI, port `flowis-sx1276 at <ip>`). Przez OTA wgrywaj obraz zbudowany
z tym samym układem partycji.

## 6. Pierwsze uruchomienie

1. Portal WiFi **`flowis-sx1276`**: WiFi, MQTT, **numer licznika `240603972`**. Klucz AES zostaw pusty.
2. Serial 115200: oczekiwane `SX1276 ready: FLOWIS+ 868.00 MHz`, potem
   `RX OK [FLOWIS] serial=240603972 …` i `total = … m3`.
3. Web UI `http://<ip>/meters`: wszystkie słyszane liczniki z RSSI. Przyda się do ustawienia anteny.
4. W HA pojawi się urządzenie „Flowis (SX1276)” z encjami:

| encja | z ramki | uwagi |
|---|---|---|
| `total_m3` | typ 1, `b[11..13]` w litrach | `total_increasing`, nadaje się do panelu Energia |
| `meter_status` | typ 1, alarm `b[15]` | diagnostyczna; ramka typu 2 jej nie nadpisuje |
| `backflow` (binary_sensor) | typ 1, `b[14]` | `problem`: ON, gdy ≠ 0; surowa wartość w atrybucie `raw` |
| `device_time` | typ 1, `b[7..10]` (bitowo) | zegar nakładki, czas lokalny bez strefy, dlatego tekst |
| `consumption_month_0_m3` | typ 2, `b[6..7]` | bieżący miesiąc; `total_increasing` (zero na początku miesiąca HA potraktuje jako reset) |
| `consumption_month_1…6_m3` | typ 2, `b[8..19]` | poprzednie miesiące, od najnowszego |
| `rssi` | — | diagnostyczna |

Dekodowanie typu 2 pochodzi z rtl_433 PR #3785 (zmergowany 28.11.2026). Wartości to `uint16` LE w litrach,
więc pojedynczy miesiąc mieści do 65,535 m³. Ramka nie ma daty: indeks 0 to „bieżący miesiąc” według
zegara nakładki (stąd przydaje się `device_time`). Ramki typu 1 i 2 przychodzą na przemian, więc encje
miesięczne pojawią się po pierwszej ramce typu 2.

## 7. Gdy nic nie przychodzi

| objaw w Serialu | co sprawdzić |
|---|---|
| `SX1276 beginFSK failed: -2` | chip nie odpowiada: zła rewizja płytki (starsze T3 mają RST na GPIO14) lub zły build |
| `radio żyje, szum/brak ramki` co chwilę | sync łapie szum, to normalne; ważne, czy pojawia się `RX OK` |
| tylko `RX ERR` / błąd CRC dla Twojego numeru | słaby sygnał lub przesunięcie częstotliwości: `FLOWIS_RXBW` 125 → 250, `FLOWIS_FREQ` 868,02 / 867,98 |
| zupełna cisza | antena 868 MHz (nie 433!) wkręcona? Nakładka nadaje co kilkadziesiąt sekund, odczekaj 2–3 min |
| RSSI ≤ −110 dBm | za daleko lub przez strop; przenieś płytkę bliżej licznika |

Do weryfikacji, czy nakładka w ogóle nadaje FLOWIS+: RTL-SDR + `rtl_433 -R 237 -f 868M -s 1000k`.

## 8. Ograniczenia, uczciwie

- Kod przeszedł testy hosta i kompiluje się w CI, ale **nie był uruchomiony na fizycznym SX1276**
  z prawdziwą nakładką. Pierwszy test w terenie zostaje po Twojej stronie.
- Profil wM-Bus (868,95 MHz) na SX1276 wymagałby doczytywania FIFO w trakcie odbioru (przerwanie
  FifoLevel). Pomiędzy FLOWIS+ a szyfrowanym OMS różnica jest w protokole, nie w sprzęcie, ale przy
  tej nakładce nie jest to potrzebne.
- RSSI z zadania FreeRTOS to próbka z chwili syncu. Jeśli pętla główna jest zajęta (WiFi/MQTT),
  odczyt może się spóźnić o ~ms. Na odbiór ramek to nie wpływa.
