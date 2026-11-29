Marlin für Renkforce RF1000, RF2000 und RF2000 v2.

**Neu gegenüber v1.0.14**
- **Reiner Single (ein Hotend, eine Halterung): X max wie in der RF-Repetier-Firmware.** Beim reinen Single sitzt das Hotend an einer anderen Stelle am Schlitten als beim Dual, deshalb ist der Fahrweg größer: RF1000 **245 mm** (vorher 240), RF2000 **230 mm** (vorher 210), RF2000 v2 **230 mm** (vorher 200). Das entspricht `X_MAX_LENGTH_PRINT` aus `RF1000.h`, `RF2000.h` und `RF2000v2.h`.
- **Dual und Dual-Schlitten (`RF_DUAL_CARRIAGE`) bleiben beim gemessenen Fahrweg:** RF1000 200, RF2000 210, RF2000 v2 200 mm, unabhängig vom Versatz.
- Orca, reiner Single: Druckbett RF1000 245 × 223, RF2000 230 × 223 (Nullpunkt 0 / −22, Sperrbereich `0x22,230x22,230x27,0x27`), RF2000 v2 230 × 285 (Nullpunkt 0 / −5).
- Startbild zeigt v1.0.15.

**Update**
- **Reiner Single:** Das Raster des Heizbett-Scans wird breiter, das EEPROM startet mit Standardwerten. Vorher `M503` sichern, danach eigene Werte setzen und `M500`. Die Z-Matrix im 24C256 bleibt erhalten, reicht aber nur so weit wie der alte Scan → **Heizbett-Scan `M3010` wiederholen.** Vor dem ersten Druck nach dem Homing mit `G1 X…` in kleinen Schritten prüfen, dass der Schlitten bis X max frei fährt.
- **Dual und Dual-Schlitten:** keine Änderung, EEPROM bleibt erhalten.

Hast du einen Dual-Schlitten mit nur einem Hotend, nimm nicht das Single-ZIP, sondern baue mit `RF_DUAL_CARRIAGE` (Config Creator: „Dual-Schlitten mit nur einem Hotend“). Das Single-ZIP fährt bis 230 mm.

Alle sechs Varianten sind gebaut. Am Drucker getestet ist der reine Single noch nicht.

Je Modell ein ZIP mit der Firmware (.hex), Configuration.h, Configuration_adv.h und LIESMICH.txt. Prüfsummen in SHA256SUMS.
