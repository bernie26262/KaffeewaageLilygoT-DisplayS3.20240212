# Testplan

## Build-Test

Nach jedem Diff:

```powershell
pio run -e KaffeewaageLilygoT-DisplayS3_20240212
```

Erwartung:

- Build ist gruen
- keine neuen Fehler
- neue Warnungen nur bewusst akzeptieren

## WebUI-Basistest

Im Browser oeffnen:

```text
http://<ip>/
```

Pruefen:

- Seite laedt
- WebSocket verbindet sich
- Gewicht wird aktualisiert
- Statusanzeige plausibel
- Zielgewicht kann eingegeben und gespeichert werden
- Buttons reagieren
- Log zeigt keine unerwarteten Fehler

## BLE-/Gaggiuino-Test

Voraussetzung: WebUI auf Shot-Waage umschalten und Gaggiuino mit `WeighMyBru` verbinden.

Pruefen:

- BLE startet nach ca. 5 Sekunden und Advertising ist aktiv
- WebUI und HMI zeigen den Bluetooth-Status korrekt
- Verbindung und Trennung erscheinen einmalig im RAM-Log
- Gewicht wird mit ungefaehr 5 Hz an die Maschine gemeldet
- TARE der Maschine tariert die Waage und bereitet die Shot-Erkennung vor
- Kommandos im Single-Dose-Modus werden ignoriert und entsprechend protokolliert
- redundante START-/STOP-Kommandos werden als `ohne Zustandsaenderung` protokolliert
- Gewichtspakete erzeugen keine laufenden Logzeilen

GaggiMate bleibt mangels verfuegbarer Testmaschine ausdruecklich ungetestet. Keine GaggiMate-spezifische Aenderung ohne spaeteren Praxistest freigeben.

## Shot-Session- und Graph-Test

- Tara auf der Shot-Seite zeigt `warte auf ersten Tropfen`
- ohne Tropfen endet die Bereitschaft nach 45 Sekunden
- erster sicher erkannter Tropfen startet Zeit und Graph automatisch
- Gewicht und Flow werden waehrend des Bezugs aktualisiert
- WebUI laedt neue Punkte inkrementell nach
- Shot endet nach dem relevanten Gewichtszuwachs automatisch
- finale Stillstandssekunden werden nicht an den Verlauf angehaengt
- Endgewicht, Zeit und Graph bleiben nach Shot-Ende sichtbar
- Wechsel auf andere WebUI-Seite und zurueck erhaelt den letzten Shot
- Browser-Neuladen erhaelt den letzten Shot aus dem RAM
- ein neuer Graph ersetzt den alten erst beim tatsaechlichen Shot-Start
- nach ESP-Neustart ist kein alter Shot-Verlauf mehr vorhanden

Direkter API-Test:

```text
http://<ip>/api/shot/samples?session=<session-id>&from=0
```

Erwartung: gueltiges JSON, maximal 160 Punkte pro Antwort und `Cache-Control: no-store`.

## Modus-, HMI- und Backlight-Test

Bei eingeschaltetem Display:

- WebUI Waage -> lokale Single-Dose-Seite vorbereitet
- WebUI Shot-Waage -> lokale Shot-Seite vorbereitet
- WebUI Daten -> Shot-Modus beendet und Daten-Uebersicht vorbereitet
- WebUI Einstellungen -> Shot-Modus beendet und nur Einstellungs-Uebersicht vorbereitet
- tiefere WebUI-Untertabs wechseln keine lokalen HMI-Unterseiten
- laufender Shot bleibt beim Verlassen im Hintergrund aktiv (siehe Legacy-Korrektur und ausstehenden Regressionstest unten)
- wartende Shot-Erkennung wird beim Verlassen verworfen

Bei ausgeschaltetem Display:

- WebUI oeffnen/aktualisieren -> Display bleibt aus
- Hauptseite oder Einstellung ueber WebUI wechseln -> Display bleibt aus
- Tara und andere WebUI-Aktionen -> Display bleibt aus
- Display-Timeout ueber WebUI aendern -> Display bleibt aus und laufender Timeout wird nicht verlaengert
- BLE-Kommando -> Display bleibt aus
- Encoder/Taster lokal bedienen -> Display wacht auf
- Gewicht um mindestens 30 g aendern -> Display wacht auf

## PWA-/Icon-Test

Direkte URLs pruefen:

```text
http://<ip>/manifest.json?v=99
http://<ip>/icon-192.png?v=99
http://<ip>/icon-512.png?v=99
http://<ip>/favicon.ico?v=99
```

Erwartung:

- Manifest liefert gueltiges JSON
- beide PNG-Icons werden angezeigt
- Favicon wird geladen
- Browser-Tab zeigt das Icon

Android-Test:

1. Seite in Chrome oeffnen
2. Menue oeffnen
3. Zum Startbildschirm hinzufuegen
4. Homescreen-Icon pruefen
5. App starten
6. Anzeige im Standalone-Modus pruefen

Bei Icon-Problemen:

- Browser-Cache umgehen, z.B. `?v=99`
- alte Homescreen-Verknuepfung loeschen
- neu hinzufuegen

## OTA-Test

Update-Seite oeffnen:

```text
http://<ip>/update
```

Firmware-Upload:

1. Firmware bauen
2. `firmware.bin` ueber Firmware-Upload hochladen
3. Erfolgsmeldung abwarten
4. per Button neu starten
5. WebUI wieder oeffnen

Eingebettete Web-Assets:

1. Firmware normal bauen und ueber `/update` hochladen
2. Erfolgsmeldung abwarten
3. per Button neu starten
4. `/manifest.json`, `/icon-192.png`, `/icon-512.png` und `/favicon.ico` pruefen
5. sicherstellen, dass kein separater Dateisystem-Upload erforderlich ist


### OTA-Dateinamen-Schutz

Falsche Datei im Firmware-Feld:

1. `spiffs.bin` oder `littlefs.bin` im Firmware-Feld auswaehlen
2. Erwartung: Meldung `Firmware: falsche Datei gewaehlt. Erwartet: firmware.bin.`
3. Upload-Klick
4. Erwartung: Upload wird clientseitig blockiert

Serverseitiger Schutz:

- Falls ein Upload die WebUI-Pruefung umgehen wuerde, muss der ESP mit HTTP 400 antworten.
- Firmware-Endpunkt akzeptiert nur `firmware.bin`.
- Ein Dateisystem-Endpunkt ist nicht mehr vorhanden.

## Storage-/Preferences-Test

Nach Storage-Aenderungen pruefen:

- gespeicherter Siebtraeger bleibt erhalten
- gespeichertes Zielgewicht bleibt erhalten
- Autodetect-Einstellung bleibt erhalten
- Gefaessgewichte bleiben erhalten
- Kalibrierwert bleibt erhalten
- Wartungs-/Statistikwerte bleiben erhalten

Kontrollsuche:

```powershell
Select-String -Path src\main.cpp -Pattern "preferences\.begin|preferences\.put|preferences\.get|preferences\.end" -CaseSensitive:$false
```

Erwartung: keine Treffer.

## Autodetect-/Save-Basistest

Autodetect EIN:

- bekanntes Gefaess auflegen
- Auto-Tara abwarten
- Save-Freigabe pruefen
- Gefaess abheben
- Save wird gesperrt

Autodetect AUS:

- manuell tara ausloesen
- Save-Freigabe pruefen
- Dose speichern
- Statistikwerte pruefen

## TFT-/HMI-Beobachtung

Ein einmaliger Grafikfehler wurde beobachtet:

- Farben invertiert
- heller/weißer Hintergrund statt dunklem Design
- bisher nicht reproduzierbar

Aktueller Umgang:

- nur beobachten
- nicht ohne Reproduktion umbauen
- bei erneutem Auftreten Foto, Zeitpunkt und Bedienkontext notieren


## Legacy-Autotara / Shot-Navigation – Pruefstand 03.12.2026

### Ursache und Korrektur

In `src/main.cpp` wurde beim Rueckwechsel aus dem Shot-Modus in `updateScaleUiModeFromHmiPage()` und `setScaleUiModeAndHmiPageFromWeb()` bisher stets `requestSingleDoseAutomationResume()` aufgerufen. Dadurch gingen Autodetect-Zustaende verloren und die Gewichtsreferenz wurde bei Wiederaufnahme neu gesetzt. Eine Gefaessabnahme waehrend der Pause bzw. Wiederaufnahme konnte dadurch unerkannt bleiben. Normale Daten-/Einstellungsseiten waren bereits seitenunabhaengig implementiert, sofern der Single-Dose-Modus aktiv und kein Sperrgrund vorhanden war.

Die Korrektur erhaelt den Zustand bei reiner Navigation. Eine echte Shot-Tara, BLE-Timer-Reset oder ein Shot-Start fordert weiterhin die Neuinitialisierung an; bei laufendem oder vorbereitetem Shot bzw. ausstehender Wiederaufnahme bleibt der entsprechende Resume-Pfad erhalten. Die HMI-/WebUI-Speicherung und die veroeffentlichte Save-ready-Anzeige werden entsprechend gesperrt. Bestehende Wizard-/Messsperren bleiben unveraendert.

### Build und Freigabestatus

- Branch: `feature/legacy-shot-scale`; Ausgangscommit `2d32015`.
- Build: `pio run -e KaffeewaageLilygoT-DisplayS3_20240212` – SUCCESS (101,91 s), vom Entwickler am 03.12.2026 bestaetigt.
- RAM: 87.548 / 327.680 Bytes (26,7 %).
- Flash: 1.924.701 / 6.553.600 Bytes (29,4 %).
- Firmware: `.pio/build/KaffeewaageLilygoT-DisplayS3_20240212/firmware.bin`.
- Firmware und Anwender-Pruefplan am 03.12.2026 an den Besitzer uebergeben.
- OTA-Upload, Neustart und alle nachfolgenden Hardwaretests: **OFFEN**, keine Rueckmeldung vorliegend.
- Status: build-geprueft, nicht hardwarevalidiert. Die T4-S3-Testergebnisse gelten nicht als Legacy-Hardwaretest.

### Anwender-Pruefplan (35 Einzeltests, alle offen)

Vorbereitung: bekanntes eingelerntes Gefaess, Kaffee, Zugriff auf WebUI; fuer E ggf. Kaffeemaschine/BLE. OTA ueber `/update` mit `firmware.bin`, Erfolg abwarten, per Button neu starten. Keine Einstellungen aendern oder neu kalibrieren. Update, Start, Display und WebUI pruefen.

A – Normalbetrieb:

- [ ] A1: Leer einschalten; 0,0 g bzw. normale Tara moeglich.
- [ ] A2: Bekanntes leeres Gefaess aufsetzen; Erkennung und Auto-Tara.
- [ ] A3: Kaffee einfuellen; korrektes Gewicht.
- [ ] A4: Gewicht wie gewohnt speichern.
- [ ] A5: Gefaess abnehmen; kurz negativ, dann automatisch 0,0 g.
- [ ] A6: Gefaess leeren und erneut aufsetzen; Auto-Tara.

B – Navigation: Vor jedem Test normale Waagenseite, leeres Gefaess aufsetzen, Auto-Tara abwarten, Kaffee einfuellen und speichern. Gefaess stehen lassen. Nach Rueckkehr abnehmen; innerhalb von 5 s ohne Tastendruck wieder 0,0 g. Auf Shot-Seite keine Tara und keinen Bezug starten.

- [ ] B1: Daten und zurueck.
- [ ] B2: Einstellungen und zurueck.
- [ ] B3: WLAN und zurueck.
- [ ] B4: Shot (5 s) und zurueck.
- [ ] B5: Shot (30 s) und zurueck.
- [ ] B6: Mehrere Seiten einschliesslich Shot und zurueck.

C – Gefaessabnahme auf anderer Seite: Vorbereitung wie B. Gefaess auf anderer Seite abnehmen; normale Waagenseite muss nach Rueckkehr automatisch 0,0 g zeigen. Shot-Automatik darf waehrend des Seitenbesuchs pausieren; keine Shot-Tara.

- [ ] C1: Daten, abnehmen, 5 s warten, zurueck.
- [ ] C2: Einstellungen, abnehmen, 5 s warten, zurueck.
- [ ] C3: WLAN, abnehmen, 5 s warten, zurueck.
- [ ] C4: Shot, abnehmen, 5 s warten, zurueck.
- [ ] C5: Wie C4, mit 30 s Wartezeit.
- [ ] C6: Leeres Gefaess erneut aufsetzen; Auto-Tara.

D – WebUI (sofern nutzbar), Vorbereitung wie B:

- [ ] D1: WebUI Shot und zurueck, Gefaess abnehmen; Auto-Tara.
- [ ] D2: WebUI Shot, Gefaess abnehmen, zurueck; Auto-Tara.
- [ ] D3: Im Shot-Modus darf kein normales Mahlgewicht gespeichert werden.
- [ ] D4: Zurueck zur Waage; Erkennung, Anzeige und Speicherung funktionieren.
- [ ] D5: HMI und WebUI zeigen nach Stabilisierung dasselbe Gewicht.

E – Shot-Waage (sofern genutzt):

- [ ] E1: Kaffeemaschine/BLE verbinden, sofern genutzt.
- [ ] E2: Shot-Seite oeffnen, Tasse aufsetzen; Gewicht sichtbar.
- [ ] E3: Shot-Tara; 0,0 g.
- [ ] E4: Espresso beziehen; Gewicht, Zeit und Flow wie gewohnt.
- [ ] E5: Waehrend Bezug Seite wechseln und zurueck; Messung laeuft weiter.
- [ ] E6: Bezug normal beenden; Messung endet ordnungsgemaess.
- [ ] E7: Tasse abnehmen, zur Waage zurueck, bei Bedarf manuell nullen.
- [ ] E8: Normaler Wiegevorgang mit bekanntem Gefaess; Erkennung, Tara, Save.

F – Neustart:

- [ ] F1: Ausschalten, Gefaess abnehmen, einschalten; normaler Start.
- [ ] F2: WLAN verbindet sich.
- [ ] F3: Bekanntes Gefaess wird weiterhin erkannt.
- [ ] F4: Kaffee einfuellen, speichern, abnehmen; Auto-Tara.

Bei Fehlern vor manueller Tara oder Neustart Testnummer, Schritte, Anzeigegewicht, Verlauf nach einigen Sekunden, Gefaesszustand, Seite und Wiederholbarkeit notieren; wenn moeglich Foto/Video. Nicht durchgefuehrte Tests separat ausweisen, nicht als bestanden markieren.

### Ergaenzende technische Sonderfaelle (nicht Bestandteil der versendeten 35 Tests)

- [ ] Shot-Tara ohne Bezug; Bereitschaft nach 45 s ablaufen lassen; Rueckkehr und normaler Single-Dose-Zyklus.
- [ ] BLE-Timer-Reset und Shot-Start; korrekte Wiederaufnahme nach Ende.
- [ ] Save-Sperre mit zuvor speicherbereitem Gewicht sowohl lokal als auch ueber WebUI pruefen.
- [ ] Wizard-/Messsperren unveraendert pruefen, ohne gespeicherte Kalibrierung/Gefaesswerte unbeabsichtigt zu aendern.

Hardwarefreigabe erst nach dokumentierter Rueckmeldung und Bewertung der nicht durchgefuehrten Tests. Bis dahin keinen hardwarevalidierten Stable-Tag setzen.
