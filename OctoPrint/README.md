# 3DArtmaker OctoPrint-Plugins für Marlin-RFxxxx

Zwei eigenständige Plugins für OctoPrint (getestet mit OctoPrint 2.0.1) an einem Renkforce RF1000 / RF2000 / RF2000 v2 mit der Marlin-RFxxxx-Firmware.

| Paket | Tab in OctoPrint | Was es macht |
|---|---|---|
| `3DArtmaker-EEPROM-Renkforce.zip` | **3DArtmaker EEPROM** | Zeigt und ändert die Renkforce-Werte, die der Marlin EEPROM Editor nicht kennt: Filament und Düse je Seite (`M3931`), Hotend-Typ (`M3930`), Sense Offset (`M3909`), Flusskompensation (`M3911`), Notfall-Pause (`M3075`), Not-Stopp (`M3076`), Sonde (`M3050`), Digit-Z-Kompensation (`M3920`), Pause-Position (`M3105`), Motorstrom (`M906`), Tastenton/Melodie (`M3924`). Speichern schreibt mit `M500` ins EEPROM. |
| `3DArtmaker-Heatmap-Renkforce.zip` | **3DArtmaker Heatmap** | Liest die Z-Kompensationsmatrix (`M3013 P1`) und zeigt sie als Heatmap mit Werten oder in 3D (drehbar, Überhöhung einstellbar). Aktive Matrix oder Matrix 1 bis 9 aus dem EEPROM; „Als aktive Matrix setzen“ schickt `M3009`. |

## Installieren

1. In OctoPrint **Einstellungen → Plugin Manager → Mehr laden …** öffnen.
2. Unter **… von einer URL** die Adresse des Plugins einfügen und **Installieren** klicken, je Plugin einmal:
   - `https://github.com/Dennis02121978/Marlin-RFxxxx/releases/download/v1.0.35/3DArtmaker-EEPROM-Renkforce.zip`
   - `https://github.com/Dennis02121978/Marlin-RFxxxx/releases/download/v1.0.35/3DArtmaker-Heatmap-Renkforce.zip`

   Ohne Internet: die ZIP-Datei unter **… von einer hochgeladenen Datei** wählen.
3. OctoPrint neu starten, wenn es danach fragt. Die Seite einmal neu laden (Strg+F5).

Oder auf dem Raspberry Pi:

```
~/oprint/bin/pip install 3DArtmaker-EEPROM-Renkforce.zip
~/oprint/bin/pip install 3DArtmaker-Heatmap-Renkforce.zip
sudo systemctl restart octoprint
```

(bei OctoPi ab 1.0 liegt pip unter `/opt/octopi/oprint/bin/pip`)

## Hinweise

- Jedes Plugin lässt sich für sich allein installieren und entfernen.
- Beide Plugins brauchen eine verbundene Marlin-RFxxxx-Firmware, 3DArtmaker EEPROM ab v1.0.30 (Filament/Düse im EEPROM).
- Während eines Drucks speichert 3DArtmaker EEPROM nichts, und in 3DArtmaker Heatmap lässt sich die aktive Matrix nicht wechseln. Lesen geht immer.
- Filament und Düse speichert die Firmware sofort. Für den Klon-Druck müssen beide Seiten gleich sein.
- Der Hotend-Typ setzt auch die PID-Werte des Hotends.
- Mikroschritte zeigt 3DArtmaker EEPROM nur an. Ändern am Display unter Konfiguration → Mikroschritte, weil sich dabei die Schritte/mm mitändern.
- Den Bereich „Filament settings“ (`M200`) im Marlin EEPROM Editor nicht für den Filamentdurchmesser benutzen: `M200` schaltet die volumetrische Extrusion ein.
- Die Matrix neu messen am Display: Konfiguration → Z Kalibrierung → Matrix Scan.

Die Quellen liegen in `3DArtmaker-EEPROM-Renkforce/` und `3DArtmaker-Heatmap-Renkforce/`.

Umstieg von den Vorgängern `OctoPrint-RFSettings` / `OctoPrint-RFHeatmap` (bis 1.0.1): diese im Plugin Manager deinstallieren, dann die neuen installieren. Lizenz GPLv3.
