#!/usr/bin/env python3
import os, sys
sys.path.insert(0, os.path.dirname(__file__))
from render_menu import image

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
B = lambda t: ("B", t)
S = lambda t: ("S", t)
A = lambda t: ("A", t)
E = lambda t, v: ("E", t, v)
T = lambda t: ("T", t)
def img(name, *panels):
    image(list(panels), os.path.join(OUT, name + ".png"))

# 01 Startbild
img("01_startbild",
    ([T("①②  3D-Artmaker  ①②"), T("③④  " + "⑤"*11 + "  ③④"),
      T("  Version v1.0.32"), T("[" + "⑦"*7 + "⑥" + " "*10 + "]")], None),
    ([T("①②  3D-Artmaker  ①②"), T("③④  " + "⑤"*11 + "  ③④"),
      T("   Marlin 2.1.2.9"), T("  Stand 06.12.2026")], None))

# 02/03 Infoseiten
img("02_infoseiten_1",
    ([T("⑧215/215° B 60/ 60°"), T("Z:  0.25  -0.03 Kmp"), T("P:   -12 L: 100%"), T("Drucker bereit.")], None),
    ([T("P:   -12     V: 100%"), T("zO:    0um zMat: An"), T("sO:   0um Aus"), T("Z:  0.25  -0.03 Kmp")], None),
    ([T("X: 100.00 mm"), T("Y:  50.00 mm"), T("Z:  0.25  -0.03 Kmp"), T("F: 100mm/s 100%")], None))
img("03_infoseiten_2",
    ([T("E0:215/215°C-> 45%"), T("E1:  0/  0°C->  0%"), T("B:  60/ 60°C-> 30%"), T("Druck  42%")], None),
    ([T("benchy.gcode"), T("Zeit:   01:23:45"), T("Fortschritt:  42%"), T("Druck  42%")], None))

# 04 Hauptmenü
img("04_hauptmenue",
    ([B("Info Seiten"), S("Schnelleinstellung"), S("Position"), S("Pause Position")], 1),
    ([S("Extruder"), S("Lüfter"), S("SD Karte"), S("Konfiguration")], 3))

# 05/06 Schnelleinstellung
img("05_schnelleinstellung",
    ([B("Hauptmenü"), A("Home alle"), A("Motoren ausschalten"), A("Objekt ausgeben")], 1),
    ([A("Objekt ausgeben"), E("Geschw. Mul.", "100"), E("Fluss Mul.", "100"), A("Heizbett parken")], 1),
    ([A("Heizbett parken"), E("X19 Licht", "aus"), A("RGB Licht: Auto"), S("Neustart")], 2))
img("06_schnelleinstellung_druck",
    ([B("Hauptmenü"), S("Druck abbrechen"), S("Objekt abbrechen"), A("Home alle")], 1),
    ([B("Nein"), A("Ja, abbrechen")], 0))

# 07 Position / Achsen bewegen
img("07_position",
    ([B("Hauptmenü"), A("Home alle"), A("Home X ok"), A("Home Y ok")], 1),
    ([A("Home X ok"), A("Home Y ok"), A("Home Z"), S("Achsen bewegen")], 3),
    ([B("Bewegung"), S("Bewege X"), S("Bewege Y"), S("Bewege Z")], 3))
img("08_achsen_bewegen",
    ([B("Achsen bewegen"), S(" 10,0  mm"), S("  1,0  mm"), S("  0,1  mm")], 2),
    ([T("Bewege Z"), T(""), T(""), T("              10.250")], None))

# 09 Pause Position
img("09_pause_position",
    ([B("Hauptmenü"), E("Position X", "   0"), E("Position Y", " 240"), E("Position Z", "  30")], 1))

# 10/11 Extruder
img("10_extruder_1",
    ([B("Hauptmenü"), E("Temp. Bed", " 60"), E("Temp. E0", "215"), E("Temp. E1", "  0")], 2),
    ([A("Extruder 0 aus"), A("Extruder 1 aus"), A("Heizbett aus"), A("Aktiver Extruder 0")], 0),
    ([A("Aktiver Extruder 1"), A("Vorheizen PLA"), A("Vorheizen ABS"), A("Abkühlen")], 1))
img("11_extruder_2",
    ([A("Filament laden"), A("Filament entladen"), A("Laden bis DMS"), A("Kaltzug sanft")], 2),
    ([A("Laden bis DMS"), A("Kaltzug sanft"), E("Fluss Mul.", "100"), A("Setze E Ursprung")], 3))

# 12 Lüfter
img("12_luefter",
    ([B("Hauptmenü"), E("Lüfter", "100%"), A("Lüfter aus"), A("Lüfter auf  25%")], 1),
    ([A("Lüfter auf  25%"), A("Lüfter auf  50%"), A("Lüfter auf  75%"), A("Lüfter auf 100%")], 3))

# 13 SD Karte
img("13_sd_karte",
    ([B("Hauptmenü"), S("Drucke Datei")], 1),
    ([B("Hauptmenü"), A("Druck pausieren"), S("Druck abbrechen"), S("Objekt abbrechen")], 1),
    ([B("Hauptmenü"), A("Druck fortsetzen"), S("Druck abbrechen")], 1))

# 14/15 Konfiguration
img("14_konfiguration_1",
    ([B("Hauptmenü"), S("Z Kalibrierung"), S("Hotends ausrichten"), A("Klon-Druck: aus")], 1),
    ([S("Filament/Düse"), S("DMS Features"), S("Temperaturen PID"), E("Beschleunigung", " 1000")], 3),
    ([E("Max v mm/s", "200"), S("Motorstrom"), S("Mikroschritte"), S("RGB Licht")], 0))
img("15_konfiguration_2",
    ([E("Gehäusel. 0A 1E 2A", "0"), E("Tastenton", "an"), E("Melodie Ende", "an"), E("X42 Mosfet1", "aus")], 1),
    ([E("X44 Mosfet2", "aus"), E("230V Ausgang", "aus"), A("Einst. speichern"), S("Werkseinstellungen")], 2),
    ([B("Nein"), A("Ja, zurücksetzen")], 0))

# 16 Z Kalibrierung
img("16_z_kalibrierung",
    ([B("Konfiguration"), A("Matrix Scan"), A("Matrix Scan PLA"), A("Matrix Scan ABS")], 1),
    ([A("Z-Offset-Scan"), E("Heizbett-Matrix", "  1"), E("Z-Kompensation", "an"), E("Z Abstand", "+0.000")], 3))

# 17 DMS Features
img("17_dms_features",
    ([B("Konfiguration"), T(" DMS   -12"), A("DMS nullen"), S("SenseOffset")], 2),
    ([S("SenseOffset"), S("Notfall Pause"), S("Digit Flow CMP"), E("Digit Z CMP", "an")], 1),
    ([S("Digit Flow CMP"), E("Digit Z CMP", "an"), S("Not-Stopp Z/E"), E("Sonde digits", " 150")], 3))
img("18_dms_untermenues",
    ([B("DMS Features"), E("Level digits", " 2500"), E("Max um", "180"), E("AutoStart", "aus")], 1),
    ([B("DMS Features"), E("Min -digits", "11000"), E("Max digits", "11000")], 1),
    ([B("DMS Features"), E("Digit Min", " 7700"), E("Digit Max", "11000"), E("dFlow %", "-30")], 3))

# 19 Temperaturen PID
img("19_temperaturen_pid",
    ([B("Konfiguration"), S("Hotend E0"), S("Hotend E1"), A("PID Extruder 0")], 1),
    ([B("Temperaturen PID"), T("V2 Original"), A("V1"), A("V2 Original")], 3),
    ([S("Hotend E1"), A("PID Extruder 0"), A("PID Extruder 1"), A("PID Heizbett")], 3))

# 20 Motorstrom / Mikroschritte
img("20_motorstrom_mikroschritte",
    ([B("Konfiguration"), E("Strom X mA", "1790"), E("Strom Y mA", "1790"), E("Strom Z mA", "1710")], 1),
    ([B("Konfiguration"), T("XY 1/16"), T("Z  1/16"), T("E  1/32")], None),
    ([S("XY aendern"), S("Z aendern"), S("E aendern"), A("Einst. speichern")], 0))

# 21 Filament/Düse
img("21_filament_duese",
    ([B("Konfiguration"), T("T0 Fil/Düse 2.85/0.4"), T("T1 Fil/Düse 2.85/0.4"), S("Filament T0")], 3),
    ([B("Filament/Düse"), T("Jetzt: 2.85"), A("1.75 mm"), A("2.85 mm")], 3),
    ([S("Düse T0"), S("Filament T1"), S("Düse T1"), T("Klon-Druck möglich")], None))

# 22 RGB Licht
img("22_rgb_licht",
    ([B("Konfiguration"), A("RGB Licht: Auto"), A("Farbe Manuell"), A("Farbe Heizen")], 1),
    ([A("Farbe Drucken"), A("Farbe Kühlen"), A("Farbe Leerlauf"), A("Farben speichern")], 3),
    ([B("RGB Farben"), E("Rot", "255"), E("Grün", "  0"), E("Blau", "  0")], 1))

# 23 Druckende: Z-Offset speichern
img("23_druckende_zoffset",
    ([T("Z im Druck +0.030 mm"), T("als Z-Offset"), T("speichern?"), T(" Nein            [Ja]")], None))
