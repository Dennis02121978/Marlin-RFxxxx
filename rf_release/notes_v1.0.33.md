Marlin für Renkforce RF1000, RF2000 und RF2000 v2.

**Neu gegenüber v1.0.32**
- **Digit Flow CMP (DMS-Flusskompensation) im Klon-Druck aus:** Im Klon-Druck drücken zwei Düsen, die Kraft am DMS ist etwa doppelt so hoch. Die Kompensation hätte sofort voll gewirkt. Solange der Klon-Druck an ist (Menü Klon-Druck oder `M605 S2`), bleiben Fluss und Tempo deshalb unverändert.
- **Neue Vorgabe −30 % Fluss / −30 % Tempo** (bisher 0 = aus): Drückt die Düse stärker als Digit Max, gibt es 30 % weniger Material und es wird 30 % langsamer, zwischen Digit Min und Digit Max anteilig. Positive Werte erhöhen bei hoher Kraft Fluss und Tempo, dadurch steigt die Kraft weiter; davon wird abgeraten.
- Startbild zeigt v1.0.33.

**Update**
- Das EEPROM bleibt beim Update erhalten, auch dFlow % / dFeed % (bisher 0 = aus). Für die neue Vorgabe: `M3911 S-30 F-30`, dann `M500`, oder im Menü DMS Features → Digit Flow CMP einstellen und Einst. speichern. Werkseinstellungen setzt ebenfalls −30 / −30, aber auch alle anderen Werte zurück.

Gebaut für alle 6 Varianten.

Je Modell ein ZIP mit der Firmware (.hex), Configuration.h, Configuration_adv.h und LIESMICH.txt. Prüfsummen in SHA256SUMS.
