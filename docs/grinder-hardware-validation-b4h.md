# B4h – Celduc-SSR: Hardware- und Funktionsvalidierung

**Datum:** 03.12.2026
**Branch:** `feature/grind-by-weight`
**Getestete Firmware:** `7e50829` (Enable guarded physical grinder SSR output)
**Basisexport:** `KaffeewaageESP_GrindByWeight_Modern.20261203_1930.zip`

Git-Stand laut Betreiber: Working Tree clean, HEAD und origin auf demselben
Commit. Alle folgenden Hardwareergebnisse sind Betreiberbeobachtungen;
dieses Dokument ist keine elektrische Sicherheitszertifizierung.

## Hardware und Konfiguration

- LilyGO T-Display S3, Demoka M-207, GPIO16 aktiv-LOW.
- 5-V-Steuerpfad mit Pegelwandler, Celduc SKA10420 als neues SSR.
- Berührschutzgehäuse fertig; Eignung der Leistungsseite und Berührschutz
  laut Betreiber fachlich bestätigt.
- Vorgänger Heschen SSR-40DA: wahrnehmbares Brummen im AUS-Zustand.
  Mit Celduc ist dieses Brummen nicht mehr wahrnehmbar. Der neue
  AUS-Leckstrom wurde nicht quantitativ gemessen.
- `GRINDER_SSR_PHYSICAL_ENABLE=1`, `GRINDER_SSR_BENCH_ENABLE=0`,
  `ENABLE_BLE_SCALE=0`. Keine Firmwareänderung in B4h.
- Automatische Mahlzeit maximal 30 s, Nachmahlen maximal 3 s,
  Software-Heartbeat-Supervisor 750 ms. Start/Nachmahlen ausschließlich lokal.

## Inbetriebnahme

| Schritt | Beobachtung | Ergebnis |
|---|---|---|
| 1 | Eignung SSR-Leistungsseite bestätigt | Bestanden |
| 2 | Steuerklemmen 3/4: AUS 0,3 V; Mahlen 4,8 V; danach 0,3 V; Kaltstart/Reset ohne Anlaufen | Bestanden |
| 3 | Netzbetrieb: kein wahrnehmbares Brummen im AUS-Zustand | Bestanden |
| 4 | Automatischer Sollgewichtsstopp, manuelles Nachmahlen, Stopp beim Loslassen und nach 3 s | Bestanden |

## B4h.5 – Sicherheits- und Praxistests

| Test | Beobachtung | Bewertung |
|---|---|---|
| 5.1 | Manueller Abbruch im automatischen Mahlbetrieb | Bestanden |
| 5.2 | Abheben des Siebträgers im Mahlbetrieb | Bestanden |
| 5.3 | Kein unbeabsichtigter Wiederanlauf nach Abbruch | Bestanden |
| 5.4 | ESP-Reset bei laufender Mühle: sofortiger Stopp, kein wahrnehmbares Anlaufen beim Neustart | Bestanden |
| 5.5 | Abschaltung nach ca. 30 s, HMI FEHLER; langer Tastendruck quittiert erst nach Abheben des Siebträgers | Bestanden |
| 5.6.1 | Mahlstart ohne Siebträger verhindert | Bestanden |
| 5.6.2 | HMI-Tara während Mahlen ausgeblendet, mittlere Taste wirkungslos; WebUI-Tara beendet Mahlen mit FEHLER; Quittierung erst nach Abheben und Auto-Tara, danach HMI-Tara wieder sichtbar | Bestanden |
| 5.6.3 | WebUI-Seitenwechsel beendet Mahlen mit FEHLER; Quittierung erst nach Abheben; auch Rückkehr von anderer Seite zu Home bricht neu lokal gestarteten Mahlvorgang ab | WebUI bestanden; HMI-Seitenwechsel nicht separat berichtet |
| 5.6.4 | WebUI-Profilwahl, Zielgewicht ändern/speichern und Tara werden im HMI synchronisiert; SSR bleibt aus; normale Navigation im Ruhezustand erhält Bereitschaft, Ausnahme Shot-Seite | Bestanden mit ToDo B5; kein separater Live-API-Negativtest |
| 5.6.5 | OTA: Mühle stoppt beim Klick auf Upload nach Dateiauswahl; Gesamttest vom Betreiber als bestanden gemeldet | Bestanden |
| 5.6.6 | 750-ms-Supervisor | Frühere Bench-Tests bestanden; kein erneuter gezielter Heartbeat-Ausfall mit realer Last |
| 5.7 | Zehn direkt aufeinanderfolgende Mahlzyklen; keine spürbare SSR-Erwärmung | Funktionaler Praxistest bestanden; keine quantitative Temperaturmessung |
| 5.8 | Dosierreihe siehe unten | Funktional bestanden; weitere Alltagserprobung |

## Dosierreihe 5.8

Soll 8,50 g; Nachlaufkorrektur 0,25 g; zehn unmittelbar aufeinanderfolgende
Mahlungen mit Bohnen. Keine Änderung der Korrektur in B4h.

| Zyklus | Endgewicht (g) | Abweichung (g) |
|---|---:|---:|
| 1 | 8,6 | +0,1 |
| 2 | 9,4 | +0,9 |
| 3 | 8,0 | -0,5 |
| 4 | 8,7 | +0,2 |
| 5 | 8,6 | +0,1 |
| 6 | 8,5 | 0,0 |
| 7 | 8,5 | 0,0 |
| 8 | 8,6 | +0,1 |
| 9 | 8,6 | +0,1 |
| 10 | 8,7 | +0,2 |

| Kennwert | Alle 10 | Zyklen 4–10 |
|---|---:|---:|
| Mittelwert (g) | 8,62 | 8,60 |
| Mittlere Abweichung (g) | +0,12 | +0,10 |
| Minimum / Maximum (g) | 8,00 / 9,40 | 8,50 / 8,70 |
| Spannweite (g) | 1,40 | 0,20 |
| Stichproben-Standardabweichung (g) | 0,339 | 0,082 |
| Innerhalb ±0,20 g (inkl. Grenze) | 8/10 | 7/7 |

Die Teilreihe dient nur zur Beschreibung; die beiden auffälligen Werte
bleiben Bestandteil der Gesamtbewertung. Ursache unbekannt. ±0,20 g ist
hier eine Auswertungsgröße, keine vorab vereinbarte Abnahmegrenze.
Vorschlag: Nachlaufkorrektur zunächst bei 0,25 g belassen und im Alltag
weitere Messwerte erfassen.

## Abschluss und Grenzen

B4h funktional abgeschlossen, vorbehaltlich Dokumentationscommit und Tag.
Die Tests belegen das beobachtete Verhalten, nicht die Abwesenheit kurzer
Schaltimpulse, eine vollständige thermische Auslegung oder eine sichere
Abschaltung bei dauerhaft leitendem SSR. Der zugängliche unabhängige
Hauptschalter und die fachlich geprüfte Netzinstallation bleiben erforderlich
(siehe [B4g](grinder-physical-release-b4g.md)).

Offene Funktionsarbeiten und Regressionstests: [Roadmap](grinder-roadmap.md).
