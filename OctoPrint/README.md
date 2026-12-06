# OctoPrint-Plugins für Marlin-RFxxxx

Zwei Plugins für OctoPrint (getestet mit OctoPrint 2.0.1) an einem Renkforce RF1000 / RF2000 / RF2000 v2 mit der Marlin-RFxxxx-Firmware.

| Paket | Tab in OctoPrint | Was es macht |
|---|---|---|
| `OctoPrint-RFSettings.zip` | **RF Einstellungen** | Zeigt und ändert die Renkforce-Werte, die der Marlin EEPROM Editor nicht kennt: Filament und Düse je Seite (`M3931`), Hotend-Typ (`M3930`), Sense Offset (`M3909`), Flusskompensation (`M3911`), Notfall-Pause (`M3075`), Not-Stopp (`M3076`), Sonde (`M3050`), Digit-Z-Kompensation (`M3920`), Pause-Position (`M3105`), Motorstrom (`M906`), Tastenton/Melodie (`M3924`). Speichern schreibt mit `M500` ins EEPROM. |
| `OctoPrint-RFHeatmap.zip` | **Heizbett-Matrix** | Liest die Z-Kompensationsmatrix (`M3013 P1`) und zeigt sie als Heatmap mit Werten oder in 3D (drehbar, Überhöhung einstellbar). Aktive Matrix oder Matrix 1 bis 9 aus dem EEPROM; „Als aktive Matrix setzen“ schickt `M3009`. |

## Installieren

1. In OctoPrint **Einstellungen → Plugin Manager → Mehr laden …** öffnen.
2. Unter **… von einer hochgeladenen Datei** die ZIP-Datei wählen und **Installieren** klicken.
3. OctoPrint neu starten, wenn es danach fragt. Die Seite einmal neu laden (Strg+F5).

Oder auf dem Raspberry Pi:

```
~/oprint/bin/pip install OctoPrint-RFSettings.zip OctoPrint-RFHeatmap.zip
sudo systemctl restart octoprint
```

(bei OctoPi ab 1.0 liegt pip unter `/opt/octopi/oprint/bin/pip`)

## Hinweise

- Beide Plugins brauchen eine verbundene Marlin-RFxxxx-Firmware, RF Einstellungen ab v1.0.30 (Filament/Düse im EEPROM).
- Während eines Drucks speichert RF Einstellungen nichts und die aktive Matrix lässt sich nicht wechseln. Lesen geht immer.
- Filament und Düse speichert die Firmware sofort. Für den Klon-Druck müssen beide Seiten gleich sein.
- Der Hotend-Typ setzt auch die PID-Werte des Hotends.
- Mikroschritte zeigt RF Einstellungen nur an. Ändern am Display unter Konfiguration → Mikroschritte, weil sich dabei die Schritte/mm mitändern.
- Den Bereich „Filament settings“ (`M200`) im Marlin EEPROM Editor nicht für den Filamentdurchmesser benutzen: `M200` schaltet die volumetrische Extrusion ein.
- Die Matrix neu messen am Display: Konfiguration → Z Kalibrierung → Matrix Scan.

Die Quellen liegen in `OctoPrint-RFSettings/` und `OctoPrint-RFHeatmap/`. Lizenz GPLv3.
