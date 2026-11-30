Marlin für Renkforce RF1000, RF2000 und RF2000 v2.

**Neu gegenüber v1.0.17**
- **Klon-Druck bei jedem Dual** (RF1000, RF2000, RF2000 v2 mit zwei Hotends): Beide Hotends drucken gleichzeitig dasselbe Teil, so entstehen zwei gleiche Teile in einem Druck. T1 sitzt fest um den Düsenversatz rechts neben T0 und fährt mit, sein Extruder bekommt dieselben Schritte (Marlin `MULTI_NOZZLE_DUPLICATION`).
  - Einschalten im Menü **Konfiguration → Klon-Druck: aus/an** (nur außerhalb eines Drucks) oder per G-Code `M605 S2` am Anfang des Start-G-Codes, ausschalten mit `M605 S0`. Nach dem Ausschalten des Druckers ist der Klon-Druck aus.
  - `M104`/`M109` für T0 heizen T1 mit, `M109` wartet auf beide. `T1` wird im Klon-Druck ignoriert.
  - Slicer: Profil mit einem Extruder. Alle Teile zusammen müssen in X schmaler sein als der Versatz minus etwa 2 mm (RF2000 unter 32 mm), die Kopie liegt rechts daneben und muss noch auf das Bett passen. Marlin prüft die Breite nicht. Beide Düsen müssen in Z gleich lang sein (Menü „Hotends ausrichten“).
- **Z-Tasten wie RF-Repetier:** Die Fahrt startet sofort beim Drücken und stoppt beim Loslassen, ein kurzer Tipp ist eine kurze Fahrt. Vorher wartete Marlin vor der ersten Bewegung 100 ms (kurze Tipps fuhren gar nicht) und sperrte nach dem Stopp 1 s lang neue Bewegungen (danach reagierten die Tasten nicht mehr). Beim Drucken bleibt der Babystep von 0,01 mm.
- Startbild zeigt v1.0.18.

**Update**
- Keine Änderung am EEPROM, die Einstellungen bleiben erhalten.

Am RF2000 Dual getestet: Z-Tasten (tippen und halten, hoch und runter). Der Klon-Druck ist gebaut, aber noch nicht am Drucker gedruckt. Rückmeldungen sind willkommen.

Je Modell ein ZIP mit der Firmware (.hex), Configuration.h, Configuration_adv.h und LIESMICH.txt. Prüfsummen in SHA256SUMS.
