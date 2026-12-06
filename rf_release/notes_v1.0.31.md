Marlin für Renkforce RF1000, RF2000 und RF2000 v2.

**Neu gegenüber v1.0.30**
- **Z-Offset-Abfrage am Druckende lesbar:** Die Frage „Z im Druck … als Z-Offset speichern?“ hat jetzt die Schaltflächen **Nein / Ja**. Bisher hießen sie „Verwerfen / Speichern“. Zusammen waren sie breiter als die Zeile, „Speichern“ überschrieb deshalb das Ende von „Verwerfen“ (auf dem Display stand ` Verwerfe[Speichern]`). Ja übernimmt die Verstellung wie bisher als Z-Offset, Nein verwirft sie.
- **Ja/Nein-Fenster auf schmalen Displays:** Passen beide Schaltflächen nicht in eine Zeile, zum Beispiel beim RF1000 (16 Zeichen) mit „Abbrechen / Drucken“ nach der Dateiwahl, zeigt das Display jetzt nur die gewählte in der Mitte. Ein `<` oder `>` am Rand zeigt, wo die andere liegt. Die Tasten links und rechts wechseln wie bisher.
- Startbild zeigt v1.0.31.

**Update**
- Das EEPROM bleibt beim Update von v1.0.30 erhalten. Von älteren Versionen gilt der Hinweis aus v1.0.30 (`M503` sichern, danach die Werte wieder senden und `M500`).

Gebaut für alle 6 Varianten.

Je Modell ein ZIP mit der Firmware (.hex), Configuration.h, Configuration_adv.h und LIESMICH.txt. Prüfsummen in SHA256SUMS.
