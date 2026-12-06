# Changelog

Zmiany w forku `grumar/flowis_wmbus_sx1262` (LilyGO LoRa32 V2.1 / SX1276).
Format: [Keep a Changelog](https://keepachangelog.com/pl/1.1.0/), wersje: [SemVer](https://semver.org/lang/pl/).
Wersja jest w [`version.h`](version.h); binarki każdego wydania są w GitHub Releases (tag `vX.Y.Z`).
Proces wydania: [RELEASING.md](RELEASING.md).

## [Unreleased]

## [1.1.0] - 2026-12-06

### Dodane
- **FLOWIS+ typ 2: zużycie miesięczne.** 7 wartości `uint16` LE w litrach (`b[6..19]`): bieżący miesiąc
  + 6 poprzednich, od najnowszego. Format według rtl_433 PR #3785 (zmergowany 28.11.2026).
  Nowe encje HA `consumption_month_0_m3` … `consumption_month_6_m3`; miesiąc 0 ma `total_increasing`.
- **Backflow** z ramki typu 1 (`b[14]`) jako `binary_sensor` (`problem`, ON przy ≠ 0) z surową wartością
  w atrybucie `raw`.
- **Zegar licznika** z ramki typu 1 (bitowo w `b[7..10]`) jako diagnostyczny sensor `device_time`.
  Wartości spoza zakresu nie są publikowane.
- Nowe pola w powiadomieniach NTFY i w logu Serial.
- Wersjonowanie: `version.h` jako jedno źródło wersji, metadane builda (`+sx1276.g<sha>` dla buildów
  spoza wydania), wersja i data builda w logu startowym; wersja trafia też do HA jako `sw_version`.
- `CHANGELOG.md`, `RELEASING.md`, wydania w CI: tag `vX.Y.Z` → GitHub Release z binarkami obu płytek.
- `test/flowis_extra_tests.h`: testy typu 2, backflow, zegara i reguł długości, współdzielone przez
  oba testy hosta (SX1262 68/68, SX1276 47/47).

### Zmienione
- `meter_status` jest publikowany tylko z ramek, które niosą alarm (typ 1), więc ramka typu 2 nie
  zeruje statusu.
- Minimalne długości ramek jak w rtl_433: L ≥ 15 dla typu 1, L ≥ 19 dla typu 2; nieznane typy są
  odbierane i widoczne w `/meters`, ale nie są dekodowane.
- Format wersji: `1.1.0+sx1276` (było `1.0.0-sx1276`).

### Poprawione
- Typ 1 z L = 13–14 był akceptowany, a alarm i backflow czytane z bajtów CRC.

## [1.0.0] - 2026-11-30

Bez osobnego tagu; stan = commit `76e5ff3` (pierwsza wersja wgrana na płytkę).

Pierwsza wersja forka na bazie upstream `filipsworks/flowis_wmbus_sx1262` @ `1981d44`.

### Dodane
- **Obsługa LilyGO TTGO LoRa32 V2.1 (T3 v1.6/1.6.1, ESP32-PICO-D4, SX1276)**, tylko profil FLOWIS+.
  Płytka wybiera się automatycznie (`ARDUINO_TTGO_LoRa32_v21new`) albo przez `FLOWIS_RADIO_SX1276`.
  - FSK 100 kbps / 50 kHz, 868,00 MHz, sync `D391D391`, 64 B przechwycenia (rozmiar FIFO SX127x).
  - RxBw 166,7 kHz jednostronnie (≈ 333 kHz, jak 312 kHz na SX1262).
  - Ręczna kalibracja obrazu po ustawieniu częstotliwości.
  - RSSI próbkowane w chwili wykrycia syncu (DIO2/GPIO32 → przerwanie → zadanie FreeRTOS).
- `test/test_sx1276.cpp` ze stubami SX1276/FreeRTOS; stub AES działa też na Linuksie (OpenSSL).
- GitHub Actions: testy hosta + kompilacja XIAO ESP32-S3 i LilyGO.
- `PORTING-LILYGO.md`: ustalenia (nakładka, OpenMQTTGateway, SX1276), wgrywanie, diagnostyka.

### Zmienione
- LilyGO: partycje **Minimal SPIFFS** (2 × 1,9 MB z OTA, 128 kB LittleFS), bo szkic ma 1,36 MB.
- Nazwa, hostname i portal zależne od radia: `flowis-sx1276` na LilyGO.

[Unreleased]: https://github.com/grumar/flowis_wmbus_sx1262/compare/v1.1.0...HEAD
[1.1.0]: https://github.com/grumar/flowis_wmbus_sx1262/compare/76e5ff3...v1.1.0
[1.0.0]: https://github.com/grumar/flowis_wmbus_sx1262/compare/1981d44...76e5ff3
