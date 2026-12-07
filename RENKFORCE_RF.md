# Marlin 2.1.2.9 für Renkforce RF1000 / RF2000 / RF2000 v2 – technische Beschreibung

Port der Funktionen der RF-Repetier-Firmware nach Marlin 2.1.2.9.

## Einstellungen

`Marlin/Configuration.h`, Block `BEGIN RF CONFIG CREATOR` … `END RF CONFIG CREATOR`. Diesen Block schreibt der
Renkforce Config Creator (Auswahl „Marlin“). Auskommentierte Werte nehmen den Standard des Modells.

| Wert | Bedeutung |
|---|---|
| `RF_MODEL` | `RF_MODEL_RF1000`, `RF_MODEL_RF2000`, `RF_MODEL_RF2000V2` |
| `RF_DUAL_EXTRUDER` | zwei Extruder |
| `RF_DUAL_CARRIAGE` | Dual-Schlitten mit nur einem Hotend (links, T0): ein Extruder, X wie T0 beim Dual (0 bis `RF_X_MAX`, z. B. RF2000 210) |
| Dual-Geometrie | Am X-Schalter steht die linke Düse (T0) auf X 0, die rechte (T1) auf X = Versatz. `RF_X_MAX` ist der Fahrweg des Schlittens, unabhängig vom Versatz: T0 druckt X 0 bis `RF_X_MAX`, T1 Versatz bis `RF_X_MAX` + Versatz (RF2000, Versatz 33,9: T0 0–210, T1 33,9–243,9). Heizbett-Scan im Bereich von T0, alle 20 mm |
| `RF_FILAMENT_DIA` | 1.75 / 2.85 / 3.00 mm |
| `RF_FILAMENT_DIA_T1` | Dual: Filament rechts (T1), nur wenn anders als links. Normaler Dual-Druck braucht es nicht (der Slicer rechnet je Extruder). Klon-Druck gibt es dann nicht (ab v1.0.21): Der Menüpunkt fehlt, `M605 S2` wird mit Fehler abgelehnt, weil T1 dort die Schritte von T0 bekäme. Ab v1.0.30 nur noch der Wert beim ersten Start, danach im Display wählbar (siehe „Filament und Düse“). |
| `RF_NOZZLE_DIA` / `RF_NOZZLE_DIA_T1` | Düse (links) und Düse rechts (T1, nur wenn anders), Vorgabe 0,4 mm. Nur für den Klon-Druck: Bei verschiedenen Düsen gibt es ihn nicht. Ab v1.0.30 nur noch der Wert beim ersten Start. |
| `RF_HOTEND` | Hotend beim ersten Start: `RF_HOTEND_V1`, `RF_HOTEND_V2` (Original), `RF_HOTEND_V3` (NTC 3950), `RF_HOTEND_E3D` (Semitec 104-GT2). Ab v1.0.9 im Betrieb umschaltbar: Menü **Konfiguration → Temperaturen PID → Hotend** oder `M3930 S1..4 [T0/1]` (wie RF-Repetier-Menü „Sens.“). Setzt Thermistor (Sensor 1000, Steinhart-Hart-Fit an die Repetier-Tabellen 3/13/8, höchstens 1,1 °C Abweichung bei 150–280 °C, `M305`) und PID (Repetier HT2/HT3/HT4, `M301`). Heizbett Sensor 3 und PID 53,74/7,48/96,52 wie Repetier. Danach am besten `M303 E0 S220 C8 U1` + `M500` |
| `RF_X_MAX`, `RF_Y_MAX`, `RF_Z_MAX` | Bauraum wie RF Repetier (`X_MAX_LENGTH_PRINT`, `Y_MAX_LENGTH`, `Z_MAX_LENGTH`), siehe „Bauraum und Home“ |
| `RF_E_STEPS` | Extruder-Schritte/mm (32 Mikroschritte) |
| `RF_T1_OFFSET_X/Y` | Versatz Düse 2 (Dual) |
| `RF_PREHEAT_HOTEND/BED` | Vorheizen 1 |
| `RF_RGB_LIGHT` | RGB-Licht (RF2000 / RF2000 v2) |
| `RF_EMERGENCY_PAUSE_MIN/MAX` | Notfall-Pause in Digits (0 = aus) |
| `RF_FLOW_COMP_*` | Digit-Flow-Kompensation |

Daraus folgen Board (`BOARD_RENKFORCE_RF1000` / `BOARD_RENKFORCE_RF2000`), Raster des Heizbett-Scans und Display
(RF1000 16x4 a00, sonst 20x4 westlich). Motorstrom, DMS-Werte und Tasten stehen am Ende von `Configuration_adv.h`.

## Bauraum und Home

Wie in der RF-Repetier-Firmware (`RF1000.h`, `RF2000.h`, `RF2000v2.h`): X=0, Y=0 und Z=0 sind die Schalter,
gehomt wird X, Y, Z nach min. G-Codes und Z-Tasten fahren nie unter Z=0 (ab v1.0.22; vorher durften die Tasten bis zum Überfahrweg darunter). Nur „Hotends ausrichten“ fährt bis zum Überfahrweg.

- RF1000: X 245 (reiner Single, wie Repetier), Dual und Dual-Schlitten 200 (gemessen), Y 245, Z 200, Überfahrweg Z 0,8 mm, Düse 2 X 33,9 / Y 0,1
- RF2000: X 230 (reiner Single, wie Repetier), Dual und Dual-Schlitten 210 (gemessen), Y 245, Z 200, Überfahrweg Z 1,3 mm, Düse 2 X 33,9 / Y 0,1
- RF2000 v2: X 230 (reiner Single, wie Repetier), Dual und Dual-Schlitten 200 (gemessen), Y 290, Z 180 (ab v1.0.13, vorher 185; der Z-Max-Schalter löst bei etwa Z 184 aus), Überfahrweg Z 3,0 mm, Düse 2 X 33,6 / Y 0

Dual: Am X-Schalter steht die linke Düse (T0) auf X 0 und die rechte (T1) auf X = Versatz. T0 fährt X 0 bis
X max, T1 vom Versatz bis X max + Versatz. Homing 80/80/9 mm/s, zweites Anfahren mit 1/20
(Repetier `HOMING_FEEDRATE_*_PRINT`, `ENDSTOP_*_BACK_MOVE`, `ENDSTOP_*_RETEST_REDUCTION_FACTOR`).
Die Koordinaten der Z-Matrix im 24C256 sind damit dieselben wie in Marlin. M3079 (Objekt ausgeben) fährt das
Bett nach unten (RF2000 / v2 bis zum Z-Max-Schalter, RF1000 bis Z max − 10) und auf Y 245.

## Z-Max-Endschalter (RF2000 / RF2000 v2)

Am unteren Ende der Z-Achse sitzt ein zweiter Schalter (`Z_MAX_PIN` 16 = PH1, low-aktiv mit Pull-up wie in der
RF-Repetier-Firmware). Ab v1.0.12 ist er eingeschaltet (`USE_ZMAX_PLUG`, nicht beim RF1000):

- Ist er ausgelöst, fährt das Bett nicht weiter nach unten, auch nicht beim Anheben vor `G28`. Vorher ratterte
  der Motor, wenn der Tisch beim Referenzieren schon unten stand.
- Fahrten nach unten ab Z 150 (`RF_Z_MAX_GUARD_HEIGHT`) laufen mit eingeschaltetem Endschalter: erst Z, dann
  X/Y/E auf der erreichten Höhe. Marlin übernimmt die Position vom Motor. Im Druck bleiben Schritte bis 1 mm
  normale Fahrten.
- Z-Taste nach unten: Der Schalter stoppt die Fahrt.
- `M3079` fährt bis zum Schalter, höchstens bis Z 210 (`RF_Z_MAX_SEEK`, Repetier `G1 Z210`).

**Vor der ersten Fahrt:** `M119` muss bei freiem Schalter `z_max: open` melden und bei gedrücktem
`z_max: TRIGGERED`. Sonst `M3079` nicht benutzen, das Bett führe bis Z 210. In Marlin ist der Schalter
noch nicht am Drucker getestet (Pin und Logik sind dieselben wie in Klipper am RF2000 v2).

## Geschwindigkeit und Beschleunigung

X/Y höchstens **200 mm/s** und **1000 mm/s²** (`DEFAULT_MAX_FEEDRATE`, `DEFAULT_MAX_ACCELERATION`, Druck- und
Fahrbeschleunigung 1000, ab v1.0.11; vorher 150 mm/s und 1200 mm/s²). Motorstrom ab Werk wie RF-Repetier: X/Y 1790 mA, Z 1710 mA, E 1465 mA, RF1000 E 1790 mA (`RF_DRV8711_CURRENT`, bis v1.0.26 überall 1800 mA; ein vorhandenes EEPROM behält seine Werte bis `M502` + `M500`). Die Grenzen sind fest: `M203`/`M201` (auch vom Slicer) und das Menü können sie nicht
überschreiten (`LIMITED_MAX_FR_EDITING`, `LIMITED_MAX_ACCEL_EDITING`), ältere Werte aus dem EEPROM werden beim
Laden darauf begrenzt. Im Slicer am besten bis **130 mm/s**: Über USB schafft der ATmega2560 nur etwa 110 kurze
Segmente (1 mm) pro Sekunde, darüber läuft der Puffer leer und Rundungen ruckeln. Abhilfe: in Orca „Arc fitting“
(G2/G3) einschalten oder die Auflösung gröber stellen (z. B. 0,05 mm).

## Bauen und flashen

```sh
pio run -e mega2560ext     # nur diese Umgebung: erweiterte Pins (PJ3 = Display D7, PD4-6, PE6/7)
avrdude -patmega2560 -cwiring -P/dev/ttyUSB0 -b115200 -D -Uflash:w:.pio/build/mega2560ext/firmware.hex:i
```

Nach dem ersten Flashen meldet Marlin „EEPROM datasize error“ und lädt Standardwerte; dann `M500`.
Serielle Verbindung zum Host **250000 Baud** (bis v1.0.3: 115200). Flashen über den Bootloader weiter mit 115200. `python3 rf_tools/build_all.py` baut alle 6 Varianten nach `rf_release/`.

**Vor dem Flashen das interne EEPROM sichern**, wenn du zu Repetier zurück willst:
`avrdude -patmega2560 -cwiring -P/dev/ttyUSB0 -b115200 -Ueeprom:r:eeprom_repetier.hex:i`

## EEPROM

- **internes EEPROM (4 KB):** Marlin-Einstellungen (`M500`/`M501`).
- **externes I2C-EEPROM 24C256 (0x50):** Heizbett-Matrizen **wie bei Repetier** (Format 7, 9 Plätze à 1536 Bytes,
  aktiver Platz im Kopf). Beide Firmwares lesen die Matrizen des jeweils anderen.
  - Beim Start wird die aktive Matrix geladen, auf das Marlin-Raster umgerechnet und die Z-Kompensation
    eingeschaltet (wie Klipper mit `bed_mesh_init`, Display zeigt „Kmp“). Abschalten mit `M3000`.
  - `M3009 S<1..9>` Platz wählen und laden, `M3011 [S]` löschen, `M3013 [S<Platz>] [P1]` ausgeben wie Repetier (`P1` = mm),
    `M3014 [S]` speichern, `M3000`/`M3001` Kompensation aus/an.
  - Ab v1.0.10 rechnet die Kompensation wie Repetier (`RF_ZCOMP_STEPPER`, Configuration_adv.h): Der Planer
    bekommt die Fahrten unverändert und ungeteilt, `renkforce.cpp` (`zcomp_update`) liest alle 2 ms die
    tatsächliche XY-Position der Motoren und gibt Z die Differenz zur Matrix als Babysteps (Temperatur-ISR,
    etwa 1000 Schritte/s). Auslaufen über die Höhe wie bisher (`M420 Z`, Standard 10 mm). Ein-/Ausschalten
    wartet, bis Z angekommen ist (vor G28 und dem Scan wird die Korrektur ganz zurückgenommen). `M114` zeigt
    die Koordinaten ohne Korrektur. Vorher zerlegte Marlin jede Fahrt in 5-mm-Stücke, das Bett ruckte dabei.
- `M3060` prüft, ob 0x49 (DMS), 0x50 und 0x51 antworten.

## Heizbett-Scan wie Repetier (`M3010`, `G29`)

`src/feature/renkforce/hbscan.cpp`, Ablauf wie RF Repetier `scanHeatBed`:
- Raster ab X 15 / Y 30 (ab Y-Schalter) alle 20 mm bis 5 mm vor Achsende, Schlangenlinie.
  RF2000: 10 × 11 Punkte, RF2000 v2: 10 × 14. Das Marlin-Mesh ist genau dieses Raster.
- Je Punkt: Leerlaufdruck messen, Bett in 0,02-mm-Schritten hoch bis ±10 Digits, in 0,004-mm-Schritten zurück
  bis ±5 Digits, wieder 0,004 mm hoch bis Kontakt, in Einzelschritten zurück bis ±5 Digits → Wert. Danach 0,3 mm runter (`RF_SCAN_CLEARANCE_MM`, Repetier 0,1 mm) und zum nächsten Punkt.
- Fehler (Z außerhalb, Bett zu uneben, Druck nicht konstant): bis zu 5 Wiederholungen.
- Ergebnis im Repetier-Format in den aktiven Platz des 24C256, Kompensation an.
- `M3010 S1` PLA / `S2` ABS: Bett 60/100 °C, Düse 100 °C, 10 min warten, scannen, dann Düse 210/240 °C,
  10 min warten und Matrix am Kalibrierpunkt (100/100) korrigieren.
- Abbrechen: Zurück-Taste 1 s halten. `G29 M …` = Marlins eigenes Abtasten.
- `M3900` Z-Offset-Scan wie Repetier `searchZOScan`, verschiebt die Matrix.
- Kein volumetrisches Extrudieren (`NO_VOLUMETRICS`, ab v1.0.25): `M200` gibt es nicht mehr. Der Slicer schickt mm Filament je Extruder (Durchmesser im Filamentprofil). Vorher schaltete ein `M200 D…` das Volumetrische ein und es kam viel zu wenig Filament.
- `M3901 [L30] [H50] [Y]` Heißmessung vor dem Druck wie Klipper `HOT_Z_PROBE` (ab v1.0.23): Zufallspunkt L..H mm (X und Y) ab dem ersten Matrixpunkt, 1. Kontakt reinigt die Düse (nur angezeigt), 2. Kontakt 5 mm daneben (Richtung zufällig, bis v1.0.23 2 mm weiter in X) zählt. Die Matrix wird um den Unterschied verschoben, nur im RAM (gilt für diesen Druck, nicht gespeichert). Düse kalt (Soll oder Ist unter `EXTRUDE_MINTEMP`) oder Wert über 0,5 mm: Heizungen aus, Druck abgebrochen (SD und Host). **Ab v1.0.36 mit `Y`:** `M3901 L20 H40 Y24` misst vorne auf der Linie Y (Höhe der Prime Line, im Slicer gesperrt), X zufällig L..H, der 2. Kontakt liegt 5 mm weiter in X. Im Start-G-Code nach dem Aufheizen und `T[initial_tool]`: `G4 S45`, `M3901 L20 H40 Y<Bettkante + 2>`, `M3001`. Der Config Creator schreibt das bei der Option „Heißmessung“ und lässt die Prime Line erst 10 mm hinter dem Messbereich beginnen (Dual: Messbereich ab Düsenversatz + 5 mm).

## DMS-Werkzeuge wie Repetier (ab v1.0.28)

`src/feature/renkforce/dmstools.cpp` und `renkforce.cpp`, Werte in Repetier-Digits:

- **Digit-Z-Kompensation (`M3920 S0|1`, ab Werk an):** Der DMS biegt sich unter der Kraft auf die Düse, die Düse sinkt
  (Repetier: etwa 0,05 mm bei 5500 Digits). Während des Drucks mit eingeschalteter Z-Kompensation gibt `zcomp_update`
  dem Bett zusätzlich |Digits| / 131072 mm (höchstens 0,23 mm) als Babysteps, gemittelt wie Repetier (Summe aus 4,
  davon 3/4 behalten). `RF_DIGIT_ZCOMP_*` in `Configuration_adv.h`. Menü DMS Features → Digit Z CMP.
- **Not-Stopp Z/E (`M3076 S<min> P<max>`, Standard ±12500, 0/0 = aus):** Mittel aus 2 Messwerten. Außerhalb der
  Grenzen lässt der Schritt-Interrupt keine Extruder-Schritte mehr hinaus (`rf_e_skip`, `stepper.cpp`, auch im
  Linear-Advance-Interrupt). Fährt dabei Z: sofort stoppen, Bett 5 mm runter, `kill()` (Neustart nötig), wie
  Repetier `doEmergencyStop`. Menü DMS Features → Not-Stopp Z/E.
- **Startlinie (`M3912 [S P E F I Y]`):** braucht G28 und Z-Kompensation. Linien ab X 15 auf Y 23 (T1 1 mm dahinter)
  in Z 0,352, E je 200 mm Linie (10–30, Standard 20, für 2,85 mm, bei anderem Filament auf gleiches Volumen
  umgerechnet). Fluss und Tempo folgen dem DMS (Flow-Kompensation kurz auf S..P Digits, Fluss −75 %, Tempo −90 %).
  Die Taste Weiter überspringt den Rest. Danach Fluss und Tempo 100 %, `G92 E0`.
- **Filament laden (`M3913 [F P]`):** heiße Düse nötig. DMS nullen, in 0,05-mm-Schritten mit F mm/s (1) schieben,
  bis |Digits| > P (2000) oder 65 mm. Pause oder Weiter bricht ab. Menü Extruder → Laden bis DMS.
- **Kaltzug (`M3914 [P]`):** Hotend auf 90 °C (wartet auch beim Abkühlen), Kaltextrusion kurz erlaubt, DMS nullen,
  langsam ziehen (0,3 mm/s, ab 5 mm schneller, bis 20 mm/s). Zugkraft über P (4000): 3,33 °C wärmer (nur solange
  unter 10 mm gezogen), sonst bis zu 5 Wiederholungen. Höchstens 240 °C und 100 mm, Hotend am Ende aus. Menü
  Extruder → Kaltzug sanft.

Das EEPROM-Layout ändert sich mit v1.0.28 (neue Werte für Digit-Z und Not-Stopp): Vorher `M503` sichern, nach dem
Flashen die eigenen Werte wieder senden (`M350` vor `M92`) und `M500`.

## Display und Tasten wie Repetier

- Startbild (Würfel, Titel, Version, Ladebalken, Marlin-Version), Texte `RF_BOOT_*` in `Configuration_adv.h`.
- Infoseiten: Seite 1 (Temperaturen, Z mit Kompensation, DMS P, Lüfter, Status), Mod-Seite (DMS, Tempo, zO,
  Z-Matrix, Sense Offset), Seite 2 (X/Y/Z, Vorschub), Seite 3 (Heizleistung), Seite 4 (Datei, Zeit, Fortschritt).
  Hoch/runter blättert, links = Seite 1 (und RGB „immer Weiß“), OK = Menü.
- Menü wie Repetier: Schnelleinstellung, Position, Pause Position, Extruder, Lüfter, SD Karte, Konfiguration (bei jedem Dual mit „Hotends ausrichten“)
  (Z Kalibrierung, DMS Features, PID, Beschleunigung, Max v, Motorstrom, RGB Licht, Gehäuselüfter, 230V,
  Einst. speichern, Werkseinstellungen). Das Original-Marlin-Menü ist entfernt.
- Hoch/runter halten (ab v1.0.26): wiederholt nach 0,5 s alle 0,3 s. Beim Ändern eines Werts (Temperaturen,
  Lüfter, Geschw./Fluss Mul., Positionen, DMS-Werte usw.) kommen erst 5 Einzelschritte, danach 5er-Schritte auf
  glatte Werte (200, 201 … 205, 210, 215). Kurz tippen = 1 Schritt. `RF_KEY_REPEAT_DELAY_MS`, `RF_KEY_REPEAT_MS`,
  `RF_KEY_FAST_AFTER` in `Configuration_adv.h`. Vorher wiederholte die Taste alle 0,3 s, immer in Einzelschritten.
- Z-Tasten: Bett fährt, solange gedrückt (auch ohne Referenzfahrt; nicht referenziert stoppt der Z-Schalter),
  referenziert nur zwischen Z 0 (Schalter) und Z max, nie darüber hinaus (ab v1.0.22).
  Im Druck 0,01 mm pro Druck (Babystep). Wurde Z im Druck mit den Tasten verstellt, fragt das Display am
  Druckende „Z im Druck … als Z-Offset speichern?“ (Nein / Ja, bis v1.0.30 Verwerfen / Speichern). Ja ändert den Z-Offset der
  Mod-Seite (`M206 Z`, EEPROM) um diesen Wert. Auf der Mod-Seite Z-Offset ±5 µm.
- Ja/Nein-Fenster (ab v1.0.31): Passen beide Schaltflächen nicht in die Zeile (z. B. RF1000, 16 Zeichen), zeigt das
  Display nur die gewählte mittig, `<` bzw. `>` zeigt zur anderen. Vorher überschrieben sich die beiden Texte.
- E-Tasten: kurz 2 mm, gehalten Dauerlauf (nur mit heißer Düse). Pause / Fortsetzen.
- Lauftext (`RF_LCD_SCROLL`): Texte, die länger als die Zeile sind, laufen durch (kurz stehen, bis zum Ende
  laufen, kurz stehen, von vorn). Das gilt für den gewählten Menüpunkt, Hinweiszeilen (z. B. „Hotends ausrichten“
  am RF1000 mit 16 Zeichen), die Statuszeile (`M117`, Meldungen) und den Dateinamen auf Seite 4 und im SD-Menü
  (`SCROLL_LONG_FILENAMES`). Tempo `RF_LCD_SCROLL_MS`, Pause `RF_LCD_SCROLL_PAUSE`.

## Tastenton und Melodie (ab v1.0.28)

- **Tastenton:** kurzer, leiser Klick bei jedem Tastendruck (2 ms / 5 kHz, `LCD_FEEDBACK_FREQUENCY_*`). OK und
  Zurück über Marlin, ab v1.0.30 auch Hoch, Runter und Rechts (vorher ohne Ton) sowie Z-, E-, Pause- und Weiter-Taste
  in `renkforce.cpp`. `SPEAKER` ist an: der Summer wird mit der Tonfrequenz getaktet, so hat die Melodie verschiedene
  Tonhöhen.
- **Melodie am Druckende:** ab v1.0.30 der Anfang von „La Cucaracha“ (in C: G G G C E, G G G C E, C C H H A A G),
  nicht das ganze Lied (`Renkforce::play_melody`). Bis v1.0.29 „Shave and a Haircut“. SD-Druck:
  aus `M1001`. Host-Druck: `M3925` im End-G-Code (Config Creator). Höchstens einmal pro Minute.
- **Schalten:** Menü Konfiguration → Tastenton / Melodie Ende, `M3924 K0|1 M0|1`, im EEPROM (`M500`). `M3925 P1` spielt
  die Melodie auch, wenn sie aus ist.

## Filament und Düse je Extruder (ab v1.0.30)

Menü **Konfiguration → Filament/Düse**: oben die aktuellen Werte (`T0 Fil/Düse 2.85/0.4`, beim Dual auch T1), darunter
**Filament T0**, **Düse T0** (beim Dual auch T1) zur Auswahl:

- Filament 1,75 / 2,85 / 3,00 mm
- Düse 0,2 / 0,3 / 0,4 / 0,5 / 0,6 / 0,8 / 1,0 mm

Die Auswahl wird sofort im EEPROM gespeichert (nur außerhalb eines Drucks wählbar). Beim Dual steht unten
„Klon-Druck möglich“ oder „Klon: gesperrt“; sind die Werte verschieden, gibt es den Punkt **T1 wie T0 setzen**. Der
Klon-Druck vergleicht genau diese Werte: sind beide Seiten gleich, ist er frei. Wird ein Wert geändert, während der
Klon-Druck an ist, und passt er nicht mehr, schaltet die Firmware den Klon-Druck aus.

Per G-Code: `M3931 [T0|1] [F<mm>] [D<mm>]`, z. B. `M3931 T1 F1.75 D0.4`. Ohne F/D zeigt `M3931` alle Werte und ob
Klon-Druck möglich ist. `M503` gibt die Zeilen mit aus. Die Werte aus der Configuration.h (`RF_FILAMENT_DIA`,
`RF_FILAMENT_DIA_T1`, `RF_NOZZLE_DIA`, `RF_NOZZLE_DIA_T1`) gelten nur beim ersten Start und nach „Werkseinstellungen“.
Das Filament benutzt die Firmware außerdem für die Menge der Startlinie (`M3912`); den Druck selbst rechnet der Slicer.

## 24-V-Ausgänge X42 / X44 (ab v1.0.28 nur auf Wunsch)

`RF_FET_OUTPUTS` in der Configuration.h (Config Creator: „24-V-Ausgänge X42 / X44 einbinden“, nur RF2000 / RF2000 v2):
dann gibt es `M3300 P1|2 S0|1` und im Menü Konfiguration „X42 Mosfet1“ / „X44 Mosfet2“. Ohne den Schalter sind die
Pins PC4 / PC5 nicht belegt. Der 230-V-Ausgang (`M3301`) bleibt immer.

## Objekte im Druck abbrechen (ab v1.0.28)

Marlin `CANCEL_OBJECTS` (`M486`). In Orca **Prozess → Andere → Objekte beschriften (Label objects)** auf
**Firmware-specific** stellen, dann schreibt Orca zu jedem Objekt `M486 S<n>` in den G-Code. Im Druck erscheint im
Display unter **Schnelleinstellung** und **SD Karte** der Punkt **Objekt abbrechen** (nur bei mehr als einem Objekt),
mit Rückfrage je Objekt. Ein abgebrochenes Objekt wird übersprungen: keine Extrusion, nur Leerfahrten. Gilt für Druck
von der SD-Karte und vom Host. Per G-Code: `M486 P<n>` bricht Objekt n ab, `M486 C` das gerade gedruckte, `M486 U<n>`
nimmt es zurück. `CANCEL_OBJECTS_REPORTING` ist aus, damit die Statuszeile nicht bei jedem Objektwechsel überschrieben
wird.

## Klon-Druck (jeder Dual mit zwei Hotends)

Beide Hotends drucken gleichzeitig dasselbe Teil: T1 sitzt fest um den Düsenversatz (RF2000 33,9 mm) rechts neben T0 und fährt mit, sein Extruder bekommt dieselben Schritte wie T0 (Marlin `MULTI_NOZZLE_DUPLICATION`, bei `RF_DUAL_EXTRUDER` eingeschaltet).

- **Einschalten:** Menü **Konfiguration → Klon-Druck: aus**, nur außerhalb eines Drucks. Ab v1.0.28 kommt vorher ein Hinweis: nur bei gleicher Düse und gleichem Filament links und rechts, sonst druckt T1 nicht richtig, und die Hotends müssen in Z ausgerichtet sein. Erst „Ja, einschalten“ schaltet ein (wird zu „Klon-Druck: an“). `M605 S2` gibt denselben Hinweis in der Konsole und kurz im Display aus. Die Firmware kennt nur die Werte aus dem Menü Filament/Düse (ab v1.0.30, vorher aus der Configuration.h), nicht die wirklich eingebaute Düse. Oder per G-Code `M605 S2` am Anfang des Start-G-Codes, vor den Temperaturen. Ausschalten mit `M605 S0` oder im Menü. Nach dem Ausschalten des Druckers ist der Klon-Druck aus.
- **Temperatur:** `M104`/`M109` für T0 setzen T1 auf dieselbe Temperatur, `M109` wartet auf beide.
- **Werkzeugwechsel:** `T1` wird im Klon-Druck ignoriert (Meldung `Klon-Druck: T1 ignoriert`).
- **Slicer:** Profil mit einem Extruder. Alle Teile zusammen müssen in X schmaler sein als der Versatz minus etwa 2 mm (RF2000 unter 32 mm), sonst druckt T1 in das Teil von T0. Die Kopie liegt um den Versatz rechts daneben und muss noch auf das Bett passen. Marlin prüft die Breite nicht.
- Beide Düsen müssen in Z gleich lang sein (Menü „Hotends ausrichten“).
- **Nur mit gleichem Filament und gleicher Düse** links und rechts (ab v1.0.21). Sind Filament oder Düse rechts anders als links (ab v1.0.30 im Menü **Filament/Düse** bzw. `M3931`, vorher `RF_FILAMENT_DIA_T1` / `RF_NOZZLE_DIA_T1`), steht im Menü **Klon: gesperrt** mit den Werten von T0 und T1 und einem Sprung ins Menü Filament/Düse, und `M605 S2` meldet `Klon-Druck gesperrt`. T1 bekäme sonst die Schritte von T0 und förderte falsch viel.

## Hotends ausrichten in Z (jeder Dual mit zwei Hotends)

Menü **Konfiguration → Hotends ausrichten** (gebaut bei jedem `RF_DUAL_EXTRUDER`: RF1000, RF2000 und RF2000 v2). Der Assistent führt über fünf Bildschirme:

1. **Vorbereiten:** Bett leer, Inbusschlüssel bereit. „Start“ setzt Bett 65 °C und beide Hotends 220 °C, dann `T0`, `G28`, Z 10 und Fahrt mit beiden Düsen in die Bettmitte (X = (X max − Versatz T1) / 2, Y = Y max / 2).
2. **Aufheizen:** Temperaturen live. Sind alle erreicht (bis 2 °C darunter), läuft eine Wartezeit von 2 Minuten, dann „Weiter“.
3. **Bett annähern:** Z und DMS-Änderung live, Schritte 1 / 0,1 / 0,05 / 0,01 mm näher bzw. 0,1 / 1 mm weg. Die Schritte fahren bis zum Überfahrweg unter Z 0 (`rf.jog`), die Z-Tasten nur bis Z 0. Ziel: Die tiefere Düse berührt das Bett gerade (DMS steigt).
4. **Ausrichten:** Klemmschraube des oberen Hotends lösen, es rutscht heiß auf das Bett wie das erste, beide liegen auf, wieder festziehen.
5. **Fertig:** Bett 10 mm absenken, Heizungen aus, danach Heizbett-Scan `M3010` und Z-Abstand prüfen.

„Abbrechen“ in den Schritten 2 bis 4 schaltet alle Heizungen aus und fährt das Bett 10 mm weg.

## RGB-Licht (RF2000 / RF2000 v2)

`src/feature/renkforce/rgblight.cpp` (Timer 4, 100 Hz, Überblenden 1 Stufe / 10 ms).
- `M3308 P0..3`: Aus, Weiß, Auto, Manuell. Auto: Heizen rot, erreicht weiß, Abkühlen blau, Leerlauf weiß,
  nach 30 s Leerlauf Farbwechsel. Farben `M3303`–`M3307` (`P1..3 S0..255` oder `R U B`), `M150 R U B` = manuell.
- Beim Einschalten blendet das Licht in die Farbe des gespeicherten Modus über.

## Was übertragen ist

| Repetier | Marlin |
|---|---|
| DRV8711-Treiber (Software-SPI, CS high aktiv) | `drv8711.cpp`, `M906` (mA), `M350`, `M122`, `M3922` (Register lesen, Test: `M3922 R3 V384` schreibt ein Register, dezimal, nicht gespeichert); Mikroschritte Standard X/Y/Z 16, E 32, im Menü Konfiguration → Mikroschritte änderbar (Schritte/mm werden mitgerechnet, speichern mit „Einst. speichern“). Treiberüberwachung (ab v1.0.27): jede Sekunde STATUS der eingeschalteten Treiber; bei Überstrom, Übertemperatur, Gate-Fehler oder 10 s Unterspannung Meldung „Treiberfehler X“, `M122`-Ausgabe und Pause. `M122` zeigt „CTRL liest falsch“, wenn die Antwort eines Treibers nicht stimmt (dann prüft die Überwachung diesen Treiber nicht) |
| DMS (ADS1100, 0x49) | `loadcell.cpp`, Werte in Repetier-Digits, `M3002` |
| Heizbett-Scan, Z-Kompensation, Z-Matrix | `hbscan.cpp`, `zmatrix.cpp` (siehe oben) |
| `FEATURE_EMERGENCY_PAUSE` | `M3075 L H` → Pause an der Pause-Position (`M3105 X Y Z`) |
| `FEATURE_SENSIBLE_PRESSURE` (Sense Offset) | `M3909 P S A` über Babysteps. Vorgabe 2500 Digits (`RF_SENSE_OFFSET_DIGITS`, bis v1.0.31 1000). Im Klon-Druck (`M605 S2`) gilt nur für diesen Druck `RF_SENSE_OFFSET_CLONE_175` 4000 bzw. `RF_SENSE_OFFSET_CLONE_285` 4200 (nach dem Filament von T0), auch wenn `M605 S2` erst nach dem AutoStart kommt. `M3909 P…` ohne Klon setzt die Schwelle wie bisher fest. |
| `FEATURE_DIGIT_FLOW_COMPENSATION` | `M3911 S F L H`. Ab v1.0.33 Vorgabe −30 % Fluss / −30 % Tempo (`RF_FLOW_COMP_FLOW_PERCENT` / `_FEED_PERCENT`, vorher 0 = aus): drückt die Düse stärker, gibt es weniger Material und es wird langsamer. Ab v1.0.35 nur noch Minus: `M3911 S30` zählt als −30, das Menü geht bis 0, ein positiver Wert im EEPROM wird beim Laden negativ (mehr Fluss bei hoher Kraft würde die Kraft weiter erhöhen). Im Klon-Druck (`M605 S2`) ist die Kompensation aus, weil zwei Düsen drücken und die Kraft etwa doppelt so hoch ist. Ab v1.0.34 wirkt sie erst ab Digit Min 7700 bis Digit Max 11000 (`RF_FLOW_COMP_MIN` / `_MAX`, wie RF Repetier: 70 % der Notfall-Pause bis zur Notfall-Pause), vorher 770–1540: das liegt mitten in der normalen Druckkraft und drosselte jeden Druck. Ein EEPROM mit genau 770 / 1540 stellt v1.0.34 beim Laden selbst um. Die Vorgabe gilt nach `M502`; ein vorhandenes EEPROM behält sonst seine Werte. |
| `FEATURE_ZERO_DIGITS` | DMS wird bei Druckstart genullt |
| Gehäuselüfter `M3120/M3121`, FETs `M3300` (ab v1.0.28 mit `RF_FET_OUTPUTS`), 230V `M3301` | wie Repetier |
| Ausgeben `M3079`, `M3060`, `M3070` | vorhanden |
| Z-Max-Endschalter (RF2000 / v2) | ab v1.0.12, siehe oben |
| SD-Karte im Drucker | Marlin `SDSUPPORT` |

Nicht übertragen: Fräsmodus/Werkstück-Scan, `M3902`, `M3939` (Viskositätstest), Temperaturausgleich der
Druckplatte, `M3029`, Wartungsintervall. (`M3901` ist hier die Heißmessung, nicht die Repetier-Konfiguration für M3900.)

## Vor dem ersten Druck prüfen

1. `M119`: Schalter frei = open, betätigt = TRIGGERED.
2. Achsen mit kleinen Wegen fahren, Richtung prüfen.
3. `M122`: alle Treiber ok.
4. `M3002`: DMS-Wert ändert sich, wenn man von unten gegen die Düse drückt.
5. `M3010` (Heizbett-Scan) mit Aufsicht, danach `M3001`.
6. Dual: Düsenversatz `M218 T1 X… Y…` mit Testdruck prüfen.

## Geänderte Marlin-Dateien

- neu: `src/feature/renkforce/*`, `src/pins/mega/pins_RENKFORCE_RF.h`, `rf_tools/`
- `Configuration.h`, `Configuration_adv.h`, `ini/features.ini`, `platformio.ini`, `core/boards.h`, `pins/pins.h`
- Einhängepunkte: `MarlinCore.cpp`, `gcode/gcode.cpp`, `gcode/calibrate/G28.cpp`, `gcode/bedlevel/abl/G29.cpp`,
  `module/endstops.cpp`, `module/probe.h/.cpp`, `module/settings.cpp`, `lcd/menu/menu_main.cpp`, `lcd/marlinui.cpp`,
  `lcd/HD44780/marlinui_HD44780.cpp`, `lcd/HD44780/lcdprint_hd44780.cpp`, `lcd/lcdprint.h` (Lauftext)
