Marlin für Renkforce RF1000, RF2000 und RF2000 v2.

**Neu gegenüber v1.0.15**
- **Menü Konfiguration → Hotends ausrichten** bei jedem Dual (RF1000, RF2000, RF2000 v2 mit zwei Hotends). Ein Assistent am Display richtet beide Düsen in Z gleich lang aus:
  1. **Vorbereiten:** Bett leer, Inbusschlüssel bereit. „Start“ fährt Home, Bett auf Z 10, beide Düsen in die Bettmitte, heizt Bett **65 °C** und **beide** Hotends **220 °C**.
  2. **Aufheizen:** Temperaturen live, sind alle erreicht, läuft eine Wartezeit von **2 Minuten**.
  3. **Bett annähern:** Z und DMS-Änderung live, Schritte 1 / 0,1 / 0,05 / 0,01 mm näher bzw. 0,1 / 1 mm weg, bis die tiefere Düse das Bett berührt.
  4. **Ausrichten:** Klemmschraube(n) lösen, das zweite Hotend rutscht heiß auf das Bett wie das erste, wieder festziehen.
  5. **Fertig:** Bett 10 mm absenken, Heizungen aus, danach Heizbett-Scan `M3010` und Z-Abstand prüfen.
  „Abbrechen“ schaltet alle Heizungen aus und fährt das Bett 10 mm weg. Bei Single und Dual-Schlitten mit einem Hotend gibt es den Punkt nicht.
- Startbild zeigt v1.0.16.

**Update**
- Keine Änderung am EEPROM, die Einstellungen bleiben erhalten.

Alle sechs Varianten sind gebaut. Am RF2000 Dual ist die Firmware geflasht, den Assistenten selbst habe ich noch nicht am Drucker durchlaufen.

Passend dazu zeigt die Klipper-Seite „Hotends ausrichten“ ab 3D-Artmaker v1.7.15 die Schritte ebenfalls bei jedem Dual.

Je Modell ein ZIP mit der Firmware (.hex), Configuration.h, Configuration_adv.h und LIESMICH.txt. Prüfsummen in SHA256SUMS.
