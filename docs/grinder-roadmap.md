# Grind-by-Weight – Roadmap nach B4h

Stand 03.12.2026. Basis: [B4h-Validierung](grinder-hardware-validation-b4h.md),
Firmware `7e50829` auf `feature/grind-by-weight`.
Die Einteilung B5–B8 ist der abgestimmte weitere Arbeitsrahmen;
Implementierung und Abnahme erfolgen schrittweise.

## B4h.6 – Sicherung des Meilensteins

- [x] Funktionale Hardware- und Praxistests dokumentiert.
- [ ] Dokumentationspatch lokal prüfen, committen und pushen.
- [ ] Stabilen annotierten Tag setzen und pushen.
- Keine Firmware- oder Konfigurationsänderung in B4h.6.

## B5 – Shot-Waage entfernen, Stoppuhr wiederherstellen

- [ ] Historischen Stoppuhr-Code aus Git bzw. ursprünglichem Projektstand
  ermitteln und HMI-/WebUI-Funktionen samt Zustandsmodell analysieren.
- [ ] Shot-Seiten in HMI und WebUI durch ursprüngliche Stoppuhr ersetzen.
- [ ] Nicht benötigte Shot-Zustände, Timer, Flow, Telemetrie, Routen und
  Abhängigkeiten inventarisieren; gezielt entfernen/deaktivieren, ohne
  gemeinsam genutzte Waagenfunktionen zu beschädigen.
- [ ] BLE ist bereits per `ENABLE_BLE_SCALE=0` deaktiviert; No-op-Stubs und
  übrige BLE-/Gaggiuino-Verweise auf Entbehrlichkeit prüfen.
- [ ] Reproduktion des B4h-Befunds: Wechsel zur Shot-Seite und zurück löscht
  Mahlbereitschaft. Mit Stoppuhr darf Navigation im Ruhezustand die
  Mahlbereitschaft nicht verlieren.
- [ ] Stoppuhrfunktion, Rückkehr zur Waage, HMI/WebUI-Synchronisation und
  unveränderte lokale Mahlfreigabe testen. Keine Fernstartmöglichkeit.

## B6 – WebUI an Grind-by-Weight anpassen

- [ ] Während aktiver Mahlsequenz ausschließlich passive Anzeige;
  sämtliche Buttons, Eingabefelder und Seitennavigation sperren.
  Bedienhoheit ausschließlich am lokalen HMI.
- [ ] Sperre für Grinding, ManualTopup und sicherheitsrelevante Settling-Phase
  anhand des tatsächlichen Serverzustands umsetzen; nach Ende nur gemäß
  tatsächlichem Zustand freigeben, insbesondere bei FEHLER.
- [ ] Bereits auf anderer Seite befindliche Clients, Neuladen/Neuöffnung,
  mehrere Clients und WLAN-Reconnect berücksichtigen. Keine durch
  automatische UI-Aktualisierung ausgelösten Abbruchkommandos.
- [ ] Live-Gewicht, Mahlzustand und passive WebSocket-Telemetrie erhalten.
- [ ] Serverseitige Sicherheitsabschaltungen und Fernstartsperre erhalten;
  UI-Sperren sind kein Ersatz. Direkte/unzulässige Kommandos separat prüfen.
- [ ] Abgleich von Profilwahl, Trichter/Skip, Sollgewicht, Tara,
  Mahlbereitschaft und Speicherung mit dem TFT-HMI; bestehende erfolgreich
  getestete Synchronisation nicht verschlechtern.
- [ ] PC- und Smartphone-Tests einschließlich PWA.

## B7 – Verständliche Fehlerdarstellung

- [ ] Fehlerursachen statt nur FEHLER (z.B. Mahlzeit überschritten)
  aus den tatsächlich verfügbaren Fehlergründen ableiten.
- [ ] HMI und WebUI konsistent darstellen; notwendiges Abheben, Auto-Tara
  und lokale Quittierung nachvollziehbar erläutern.
- [ ] Fehlerverriegelung, Abbruch, Wiederanlaufsperre und Quittierungslogik
  unverändert sicher halten.

## B8 – Integration und Alltagserprobung

- [ ] Host-Tests und PlatformIO-Build je Änderung; Hardware-Regressionen
  passend zum Änderungsumfang (B4h-Prüfplan als Referenz).
- [ ] HMI-Seitenwechsel während Mahlen separat prüfen, soweit erreichbar;
  direkte WebAPI-Fernstart-Sperre prüfen, ohne Motorlast.
- [ ] Supervisor: vorhandene Bench-Evidenz erhalten; kein erzwungener
  Fehler mit angeschlossener Motorlast erforderlich.
- [ ] Dosierwerte mit unterschiedlichen Profilen, Mahlgraden und Pausen
  sammeln; Nachlaufkorrektur 0,25 g zunächst unverändert lassen.
- [ ] Abschlussdokumentation, Git-Commit/Push und stabiler Tag.

## Vorgehensregeln

Vor jedem Arbeitspaket aktuellen Git-Stand und Repo-ZIP prüfen, kleine
nachvollziehbare Diffs erstellen, gezielt testen, erst danach committen.
Bei Änderungen an Ausgabe-/Sicherheitslogik zunächst ohne Motorlast prüfen.
Keine Nebenarbeiten an den separaten Legacy- oder T4-S3-Projekten.
