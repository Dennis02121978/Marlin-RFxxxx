Marlin für Renkforce RF1000, RF2000 und RF2000 v2.

**Neu gegenüber v1.0.31**
- **Sense Offset: neue Vorgabe 2500** (bisher 1000 Digits). Menü Konfiguration → DMS Features → SenseOffset → Level digits, bzw. `M3909 P`. Die Zahl ist dieselbe wie die Vorgabe für `force_threshold` in Klipper.
- **Sense Offset im Klon-Druck mit eigener Schwelle:** Im Klon-Druck drücken zwei Düsen auf das Bett, die Kraft am DMS ist höher. Solange der Klon-Druck an ist (Menü Klon-Druck oder `M605 S2`), gilt deshalb automatisch **4000** bei 1,75 mm und **4200** bei 2,85 / 3,00 mm Filament (Filament von T0 im Menü Filament/Düse). Der eingestellte Wert bleibt unverändert und gilt danach wieder. Das klappt auch, wenn `M605 S2` erst im Start-G-Code nach dem AutoStart kommt. Die Mod-Seite zeigt hinter `sO` die gerade benutzte Schwelle.
- `M3909 P…` setzt die Schwelle wie bisher fest, auch im Klon-Druck.
- Startbild zeigt v1.0.32.

**Update**
- Das EEPROM bleibt beim Update von v1.0.30 oder v1.0.31 erhalten, **auch der alte Wert 1000**. Für die neue Vorgabe: `M3909 P2500 D1`, dann `M500`, oder im Menü Level digits auf 2500 stellen und Einst. speichern. Werkseinstellungen setzt ebenfalls 2500, aber auch alle anderen Werte zurück.

Gebaut für alle 6 Varianten.

Je Modell ein ZIP mit der Firmware (.hex), Configuration.h, Configuration_adv.h und LIESMICH.txt. Prüfsummen in SHA256SUMS.
