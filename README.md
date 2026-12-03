# Kaffeewaage ESP32 Grind-by-Weight

Eigenstaendige Grind-by-Weight-Muehlensteuerung auf Basis eines LilyGO T-Display S3,
abgeleitet aus der Single-Dose-Kaffeewaage.

## Aktueller Projektstand (B4h, 03.12.2026)

- Getestete Firmware: `7e50829` auf `feature/grind-by-weight`.
- Demoka M-207 mit Celduc SKA10420; physischer SSR-Ausgang GPIO16 aktiv-LOW.
- Automatische Profil-/Tara-Logik, Sollgewichtsstopp, manuelles Nachmahlen
  und Sicherheitsabschaltungen im realen Mahlbetrieb getestet.
- Mahlstart und Nachmahlen ausschliesslich lokal am TFT.
- BLE bereits deaktiviert; verbliebene Shot-Seiten werden in B5 durch
  die urspruengliche Stoppuhr ersetzt.
- [B4h Hardware- und Funktionsvalidierung](docs/grinder-hardware-validation-b4h.md)
- [Roadmap B5–B8](docs/grinder-roadmap.md)

Die nachfolgende Beschreibung enthaelt auch geerbte Funktionen des
Single-Dose-Projekts; Shot-/BLE-Eintraege sind keine Freigabe fuer diese
Funktionen im Grind-by-Weight-Betrieb.

Das Projekt kombiniert:

- HX711-Waegemessung
- TFT-Bedienung am Geraet
- Rotary-Encoder-/Taster-Bedienung
- WLAN-WebUI mit WebSocket-Live-Status
- OTA-Update mit einem einzigen Firmware-Binary
- persistente Einstellungen ueber NVS/Preferences
- PWA-/Homescreen-Integration fuer Smartphone/Tablet
- WeighMyBru-kompatible BLE-Waage (geerbt, aktuell deaktiviert)
- automatische Shot-Erkennung mit Timer, Gewicht, Flow und Live-Graph (geerbt, zur Entfernung vorgesehen)
- HMI-orientiertes Bedienkonzept als Basis fuer eine spaetere Touch-Display-Version

## Aktueller Architekturstand

Die groessten Projektbereiche sind inzwischen aus `main.cpp` herausgeloest:

| Bereich | Dateien | Zweck |
|---|---|---|
| App-State | `src/app_state.h` | Gemeinsamer Zustand fuer WebUI/JSON-Ausgabe |
| WebUI/WebSocket | `src/coffee_web.h`, `src/coffee_web.cpp` | Eingebettete WebUI, WebSocket-Kommandos, PWA-Manifest/Icon-Routen |
| OTA | `src/coffee_ota.h`, `src/coffee_ota.cpp` | `/update`-Seite fuer Firmware-Upload |
| Storage | `src/coffee_storage.h`, `src/coffee_storage.cpp` | NVS/Preferences lesen/schreiben |
| BLE-Waage | `src/ble_scale.h`, `src/ble_scale.cpp` | WeighMyBru-GATT-Service, Gewichtsmeldungen, Maschinenkommandos und RAM-Diagnoselog |
| Shot-Session | `src/shot_session.h`, `src/shot_session.cpp` | automatische Shot-Erkennung, Zeit, Messpunkte und geglaettete Flowrate |
| Hardware/UI-Hauptlogik | `src/main.cpp` | Waage, TFT, Taster/Encoder, Modus- und Ablaufsteuerung |
| Pins | `src/pin_config.h` | Pinbelegung |
| Eingebettete Web-Assets | `assets/` | PWA-/Homescreen-Icons und Favicon, direkt in die Firmware gelinkt |

## Build

Standard-Environment:

```powershell
pio run -e KaffeewaageLilygoT-DisplayS3_20240212
```

## OTA-Update

Die Kaffeewaage hat eine eigene Update-Seite:

```text
http://<ip-der-kaffeewaage>/update
```

Dort wird nur noch das Firmware-Binary `firmware.bin` hochgeladen. Die WebUI, das Manifest sowie die PWA-/Browser-Icons sind Bestandteil derselben Firmware. Ein separates Dateisystem-Image wird nicht mehr benoetigt.

Nach erfolgreichem Upload startet der ESP nicht automatisch neu. Der Neustart erfolgt bewusst per Button auf der Update-Seite.

## WebUI

Die Haupt-WebUI ist als eingebettetes HTML/CSS/JS in `src/coffee_web.cpp` umgesetzt. Die PWA-Icons und das Favicon liegen unter `assets/` und werden ueber `board_build.embed_files` direkt in die Firmware eingebettet.

Wichtige Routen:

| Route | Bedeutung |
|---|---|
| `/` | Haupt-WebUI |
| `/ws` | WebSocket fuer Live-State und Kommandos |
| `/api/shot/samples` | inkrementeller RAM-Verlauf des laufenden oder letzten Shots |
| `/update` | OTA-Update-Seite |
| `/manifest.json` | PWA-Manifest aus Firmware |
| `/icon-192.png` | 192x192 Homescreen-Icon aus Firmware |
| `/icon-512.png` | 512x512 Homescreen-Icon aus Firmware |
| `/favicon.ico` | Browser-Favicon aus Firmware |

## Dokumentation

Details stehen im Ordner `docs/`:

- `docs/architecture.md`
- `docs/ble-shot-scale.md`
- `docs/hmi-ui-concept.md`
- `docs/webui-pwa-ota.md`
- `docs/wifi-provisioning.md`
- `docs/storage.md`
- `docs/test-plan.md`

## Hinweise zum aktuellen Cleanup-Stand

Bereits erledigt:

- PWA-/Homescreen-Icons integriert
- OTA-Komponente ausgelagert
- OTA-Dateinamen-Schutz fuer `firmware.bin` integriert
- Storage-Komponente eingefuehrt
- alte direkte Preferences-Kommentarreste aus `main.cpp` entfernt
- alter Kaninchenheizung-Web-Placeholder-Processor entfernt
- alte auskommentierte Debug-/Testbloecke entfernt

Beobachtungspunkt:

- Ein einmaliger TFT-/HMI-Grafikfehler mit invertierten Farben bzw. hellem Hintergrund wurde beobachtet, war aber bisher nicht reproduzierbar.
