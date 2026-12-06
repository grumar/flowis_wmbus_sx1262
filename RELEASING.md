# Branche, wersje i wydania

## Branche

| branch | rola | kto pisze |
|---|---|---|
| `master` | **tylko wydania.** Każdy commit na `master` ma tag `vX.Y.Z` i GitHub Release z binarkami. | merge z `release/*` lub `hotfix/*` |
| `develop` | integracja: tu trafiają skończone funkcje przed wydaniem; CI buduje binarki „dev” | merge z `feature/*` |
| `feature/<krótki-opis>` | jedna funkcja lub zmiana, np. `feature/wmbus-sx1276-fifo` | od `develop` |
| `release/X.Y.Z` | przygotowanie wydania: podbicie `version.h` i sekcja w `CHANGELOG.md` | od `develop` |
| `hotfix/X.Y.Z` | pilna poprawka wydanej wersji (PATCH) | od `master` |
| `upstream` | lustro `filipsworks/flowis_wmbus_sx1262` `master`, bez własnych zmian | tylko synchronizacja |

`lilygo-sx1276` to historyczny branch pierwszego portu. Jego zawartość jest w `v1.0.0` i `v1.1.0`
na `master`, więc można go usunąć.

## Numery wersji

`MAJOR.MINOR.PATCH+<radio>[.g<sha>]`, np. `1.1.0+sx1276`:

- **MAJOR**: zmiana niekompatybilna (inne topiki MQTT lub `unique_id`, inny format `config.json`,
  zmiana tablicy partycji wymagająca wgrania po USB).
- **MINOR**: nowe funkcje lub encje, zgodne wstecz (np. typ 2 w 1.1.0).
- **PATCH**: same poprawki.
- `+sx1276` / `+sx1262`: płytka (metadane, nie wpływają na kolejność wersji).
- `.g<sha>`: build spoza wydania (branch, PR). Binarka z `.g` nie jest wydaniem; po `sha` zawsze
  da się znaleźć commit.

Wersję widać w logu startowym (`Flowis (SX1276) 1.1.0+sx1276 boot (built …)`), w stopce web UI
i w HA (Urządzenie → Oprogramowanie).

## Wydanie krok po kroku

```bash
git switch develop && git pull
git switch -c release/1.2.0
# 1. version.h:     #define FW_VERSION_BASE "1.2.0"
# 2. CHANGELOG.md:  przenieś wpisy z [Unreleased] do "## [1.2.0] - RRRR-MM-DD",
#                   zaktualizuj linki porównań na dole
git commit -am "Wydanie 1.2.0"
git switch master && git merge --no-ff release/1.2.0
git tag -a v1.2.0 -m "1.2.0"
git push origin master v1.2.0
git switch develop && git merge master && git push   # develop dostaje bump wersji
```

Po pushu tagu CI:
1. sprawdza, że tag = `FW_VERSION_BASE` = sekcja `## [X.Y.Z]` w `CHANGELOG.md` (inaczej build pada);
2. uruchamia testy hosta i kompiluje obie płytki bez `.g<sha>`;
3. tworzy GitHub Release z opisem z changeloga i plikami
   `flowis-lilygo-sx1276-vX.Y.Z.merged.bin` (do wgrania od `0x0`) oraz osobnymi
   `bootloader` / `partitions` / `app` (do OTA i wgrywania trzech plików).

## Codzienna praca

- Każda zmiana trafia do `CHANGELOG.md` pod `## [Unreleased]` w tym samym commicie lub PR
  (Dodane / Zmienione / Poprawione / Usunięte).
- `feature/*` → PR do `develop`; CI musi być zielone.
- Do testów na płytce bierz artefakt z runu brancha. Wersja `…+sx1276.g<sha>` mówi, z czego jest.

## Synchronizacja z upstream

```bash
git fetch https://github.com/filipsworks/flowis_wmbus_sx1262 master:upstream
git push origin upstream
git switch -c feature/sync-upstream develop && git merge upstream   # konflikty rozwiązuj tutaj
```

Nie używaj „Sync fork” na `master` w GitHubie, bo wciągnąłby upstream z pominięciem procesu wydania.
