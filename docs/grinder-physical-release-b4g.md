# B4g.1 – Expliziter physischer SSR-Ausgang (Quellcode vorbereitet)

**Basis:** Nutzer-ZIP `KaffeewaageESP_GrindByWeight_Modern.20261119_2355.zip`,
`feature/grind-by-weight`, Commit `e359ebe` mit lokal modifizierter
`platformio.ini` (`PHYSICAL=0`, `BENCH=1`).

## Drei Build-Modi

| PHYSICAL | BENCH | Ergebnis |
|---|---|---|
| 0 | 0 | OFF-only, GPIO16 immer HIGH |
| 0 | 1 | Bench: LOW nur nach Guard-Freigabe und Supervisor |
| 1 | 0 | Physischer Betrieb: dieselbe Guard- und Supervisor-Kette |
| 1 | 1 | Compilerfehler, nicht zulässig |

Ungültige Werte außerhalb von 0/1 erzeugen ebenfalls Compilerfehler.
Ohne beide Flags ist OFF-only der Standard. Die bisherige lokale
`platformio.ini` wird durch diesen Patch **nicht verändert**.

Der physische Modus arbeitet ausschließlich über die bereits vorhandene
lokale Encoder-/Tasterlogik, `GrinderCycleGate` und `GrinderOutputGuard`.
Die 30-s-/3-s-Grenzen, die Sensorfrische, Kontextprüfungen, der
WebUI-Notabbruch, die OTA-Neustartsperre und der Core-0-Heartbeat bleiben
unverändert. Sowohl Bench als auch Physical starten die Supervisor-Task.
Schlägt das Starten der Task fehl, bleibt HIGH erhalten.

Der serielle Monitor meldet den gewaehlten Ausgangsmodus beim Start.
Die Debug-Serienausgabe `wouldPermit` meldet weiterhin nur die Entscheidung
des Guards. Sie ist **keine GPIO-Messung**. Die HMI zeigt in Physical
`MAHLT`, `NACHMAHLT` etc. statt `SIM MAHLT` an. Einige ältere
Diagnose-Strings in `main.cpp` stammen aus den Simulationsphasen und
werden getrennt aufgeräumt; sie sind nicht als SSR-Messwert zu verstehen.

## Host-Prüfung

Im Repo-Root:

```sh
g++ -std=c++11 -Wall -Wextra -Werror -Isrc -Itest_host/fakes \
  src/grinder_relay.cpp src/grinder_output_guard.cpp \
  test_host/grinder_relay_b4c2a_test.cpp -o /tmp/gbw_off_test
/tmp/gbw_off_test

g++ -std=c++11 -Wall -Wextra -Werror -DGRINDER_SSR_BENCH_ENABLE=1 \
  -Isrc -Itest_host/fakes src/grinder_relay.cpp \
  src/grinder_output_guard.cpp test_host/grinder_relay_b4c2b_bench_test.cpp \
  -o /tmp/gbw_bench_test
/tmp/gbw_bench_test

g++ -std=c++11 -Wall -Wextra -Werror -DGRINDER_SSR_PHYSICAL_ENABLE=1 \
  -Isrc -Itest_host/fakes src/grinder_relay.cpp \
  src/grinder_output_guard.cpp test_host/grinder_relay_b4c2b_bench_test.cpp \
  -o /tmp/gbw_physical_test
/tmp/gbw_physical_test
```

Zusaetzlich muss eine Uebersetzung mit PHYSICAL=1 und BENCH=1 sowie mit
ungueltigen Flag-Werten durch `#error` abbrechen.

## Wichtig fuer die Inbetriebnahme

1. Der Patch **aktiviert den physischen Modus noch nicht**. Zur Umstellung
   spaeter in `platformio.ini` nur `PHYSICAL=1` und `BENCH=0` verwenden.
2. Vor dem ersten Flashen mit aktiviertem physischem Ausgang bleibt die
   Demoka abgesteckt, der Anschluss ist isoliert/beruehrungssicher und
   die Netzverdrahtung wurde entsprechend geprueft.
3. Beim Test des physisch unter Spannung stehenden SSR weiterhin nur
   die beruehrungssichere 3,3-/5-V-Seite messen. Kein Oszilloskop mit
   geerdeter Masse an SSR-Leistungsklemmen!
4. Firmware und FreeRTOS-Supervisor ersetzen weder eine unabhaengige
   Netzabschaltung noch einen Schutz gegen ein dauerhaft leitendes SSR.
   Ein mechanischer Hauptschalter muss zugaenglich bleiben.
5. Ein Host-Test ersetzt keinen PlatformIO-Build und keinen Hardwaretest.
   Erst nach erfolgreich abgeschlossenem Teststand committen/pushen.
