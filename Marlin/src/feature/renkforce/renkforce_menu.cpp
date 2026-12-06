/**
 * Marlin 3D Printer Firmware
 * Copyright (c) 2020 MarlinFirmware [https://github.com/MarlinFirmware/Marlin]
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 */

/**
 * Main menu like the RF Repetier firmware (uimenu.h UI_MENU_MAIN) and the Klipper rf_display.cfg:
 *
 *  Hauptmenü
 *   Schnelleinstellung   Druck abbrechen, Home alle, Motoren aus, Objekt ausgeben, Geschw./Fluss Mul.,
 *                        Heizbett parken, X19 Licht, RGB Licht, Neustart
 *   Position             Home alle/X/Y/Z, Achsen bewegen
 *   Pause Position       X, Y, Z
 *   Extruder             Temperaturen, aus, Vorheizen PLA/ABS, Abkühlen, Filament laden/entladen, Fluss, E-Ursprung
 *   Lüfter               Lüfter %, aus, 25/50/75/100 %
 *   SD Karte             Drucke Datei, pausieren, fortsetzen, abbrechen
 *   Konfiguration        Z Kalibrierung, Hotends ausrichten (Z, RF2000 v2 Dual), DMS Features, Temperaturen (PID), Beschleunigung, Feedrate,
 *                        Motorstrom, Gehäuselüfter, 230V, Speichern, Werkseinstellungen
 */

#include "../../inc/MarlinConfig.h"

#if ALL(RENKFORCE_RF, HAS_MARLINUI_MENU)

#include "renkforce.h"
#include "../../lcd/menu/menu_item.h"
#include "../../gcode/queue.h"
#include "../../MarlinCore.h"
#include "../../module/planner.h"
#include "../../module/motion.h"
#include "../../module/temperature.h"
#include "../../module/settings.h"
#if ENABLED(MULTI_NOZZLE_DUPLICATION)
  #include "../../module/tool_change.h"
#endif
#if HAS_LEVELING
  #include "../bedlevel/bedlevel.h"
#endif
#if ENABLED(CASE_LIGHT_ENABLE)
  #include "../caselight.h"
#endif
#if HAS_MEDIA
  #include "../../sd/cardreader.h"
#endif


static bool m_bool;
static uint8_t m_u8;
static float m_float;
static uint16_t m_u16, m_u16b;

#define PRE1 "M140 S" STRINGIFY(PREHEAT_1_TEMP_BED) "\nM104 S" STRINGIFY(PREHEAT_1_TEMP_HOTEND)
#define PRE2 "M140 S" STRINGIFY(PREHEAT_2_TEMP_BED) "\nM104 S" STRINGIFY(PREHEAT_2_TEMP_HOTEND)

// ---- confirmations ------------------------------------------------------------------------

#if ENABLED(CANCEL_OBJECTS)
  // Objekte im Druck abbrechen (M486): Marlins Liste der Objekte aus dem G-Code (Orca: Objekte beschriften)
  #include "../cancel_object.h"
  void menu_cancelobject();
  #define RF_CANCEL_OBJECT_ITEM() do{ if (printingIsActive() && cancelable.object_count > 1) \
    SUBMENU_F(F("Objekt abbrechen"), []{ editable.int8 = -1; ui.goto_screen(menu_cancelobject); }); }while(0)
#else
  #define RF_CANCEL_OBJECT_ITEM() NOOP
#endif

static void menu_rf_abort() {
  START_MENU();
  BACK_ITEM_F(F("Nein"));
  ACTION_ITEM_F(F("Ja, abbrechen"), []{ ui.abort_print(); ui.return_to_status(); });
  END_MENU();
}

static void menu_rf_reset() {
  START_MENU();
  BACK_ITEM_F(F("Nein"));
  ACTION_ITEM_F(F("Ja, neu starten"), []{ hal.reboot(); });
  END_MENU();
}

static void menu_rf_defaults() {
  START_MENU();
  BACK_ITEM_F(F("Nein"));
  ACTION_ITEM_F(F("Ja, zurücksetzen"), []{ settings.reset(); settings.save(); ui.return_to_status(); });
  END_MENU();
}

// ---- RGB Licht (RF Repetier: "RGB Licht: Weiss/Auto/Manuell/Aus", stored at once) ------------

static void save_now() { if (!printingIsActive()) settings.save(); }   // AVR: only changed bytes are written

#if PIN_EXISTS(RF_RGB_R)
  static FSTR_P rgb_label() {
    if (rf_rgb.force_white) return F("RGB Licht: Weiss (T)");
    switch (rf.settings.rgb_mode) {
      case RF_RGB_OFF:    return F("RGB Licht: Aus");
      case RF_RGB_WHITE:  return F("RGB Licht: Weiss");
      case RF_RGB_MANUAL: return F("RGB Licht: Manuell");
      default:            return F("RGB Licht: Auto");
    }
  }
  static void rgb_next() {
    rf_rgb.set_mode(rf_rgb.force_white ? rf.settings.rgb_mode : (rf.settings.rgb_mode + 1) % 4);
    save_now();
  }

  static uint8_t rgb_set;   // color set edited in menu_rf_rgb_color
  static void menu_rf_rgb_color() {
    START_MENU();
    BACK_ITEM_F(F("RGB Farben"));
    uint8_t * const c = rf.settings.rgb[rgb_set];
    EDIT_ITEM_FAST_F(uint8, F("Rot"),   &c[0], 0, 255, rf_rgb.colors_changed);
    EDIT_ITEM_FAST_F(uint8, F("Grün"),  &c[1], 0, 255, rf_rgb.colors_changed);
    EDIT_ITEM_FAST_F(uint8, F("Blau"),  &c[2], 0, 255, rf_rgb.colors_changed);
    END_MENU();
  }

  static void menu_rf_rgb() {
    START_MENU();
    BACK_ITEM_F(F("Konfiguration"));
    ACTION_ITEM_F(rgb_label(), rgb_next);
    #define _RGB_SET(L, N) ACTION_ITEM_F(F(L), []{ rgb_set = N; ui.push_current_screen(); ui.goto_screen(menu_rf_rgb_color); })
    _RGB_SET("Farbe Manuell",  RF_RGB_C_MANUAL);
    _RGB_SET("Farbe Heizen",   RF_RGB_C_HEATING);
    _RGB_SET("Farbe Drucken",  RF_RGB_C_PRINTING);
    _RGB_SET("Farbe Kühlen",   RF_RGB_C_COOLING);
    _RGB_SET("Farbe Leerlauf", RF_RGB_C_IDLE);
    ACTION_ITEM_F(F("Farben speichern"), save_now);
    END_MENU();
  }
#endif

// ---- Schnelleinstellung ----------------------------------------------------------------------

static void menu_rf_quick() {
  START_MENU();
  BACK_ITEM_F(F("Hauptmenü"));
  if (printingIsActive()) SUBMENU_F(F("Druck abbrechen"), menu_rf_abort);
  RF_CANCEL_OBJECT_ITEM();
  GCODES_ITEM_F(F("Home alle"), FPSTR(G28_STR));
  GCODES_ITEM_F(F("Motoren ausschalten"), F("M84"));
  if (!printingIsActive()) GCODES_ITEM_F(F("Objekt ausgeben"), F("M3079"));
  EDIT_ITEM_FAST_F(int3, F("Geschw. Mul."), &feedrate_percentage, 10, 999);
  EDIT_ITEM_FAST_F(int3, F("Fluss Mul."), &planner.flow_percentage[active_extruder], 10, 999, []{ planner.refresh_e_factor(active_extruder); });
  if (!printingIsActive()) GCODES_ITEM_F(F("Heizbett parken"), F("G27"));
  #if ENABLED(CASE_LIGHT_ENABLE)
    EDIT_ITEM_F(bool, F("X19 Licht"), &caselight.on, []{ caselight.update_enabled(); save_now(); });
  #endif
  #if PIN_EXISTS(RF_RGB_R)
    ACTION_ITEM_F(rgb_label(), rgb_next);
  #endif
  if (!printingIsActive()) SUBMENU_F(F("Neustart"), menu_rf_reset);
  END_MENU();
}

// ---- Position ---------------------------------------------------------------------------------

static void menu_rf_position() {
  START_MENU();
  BACK_ITEM_F(F("Hauptmenü"));
  GCODES_ITEM_F(F("Home alle"), FPSTR(G28_STR));
  GCODES_ITEM_F(axis_is_trusted(X_AXIS) ? F("Home X ok") : F("Home X"), F("G28 X"));
  GCODES_ITEM_F(axis_is_trusted(Y_AXIS) ? F("Home Y ok") : F("Home Y"), F("G28 Y"));
  GCODES_ITEM_F(axis_is_trusted(Z_AXIS) ? F("Home Z ok") : F("Home Z"), F("G28 Z"));
  SUBMENU_F(F("Achsen bewegen"), menu_move);
  END_MENU();
}

static void menu_rf_pausepos() {
  START_MENU();
  BACK_ITEM_F(F("Hauptmenü"));
  EDIT_ITEM_FAST_F(int4, F("Position X"), &rf.settings.pause_pos[0], int16_t(X_MIN_POS), int16_t(X_MAX_POS));
  EDIT_ITEM_FAST_F(int4, F("Position Y"), &rf.settings.pause_pos[1], int16_t(Y_MIN_POS), int16_t(Y_MAX_POS));
  EDIT_ITEM_FAST_F(int4, F("Position Z"), &rf.settings.pause_pos[2], 0, int16_t(Z_MAX_POS));
  END_MENU();
}

// ---- Extruder ---------------------------------------------------------------------------------

static void menu_rf_extruder() {
  START_MENU();
  BACK_ITEM_F(F("Hauptmenü"));
  EDIT_ITEM_FAST_F(int3, F("Temp. Bed"), &thermalManager.temp_bed.target, 0, BED_MAX_TARGET, thermalManager.start_watching_bed);
  EDIT_ITEM_FAST_F(int3, F("Temp. E0"), &thermalManager.temp_hotend[0].target, 0, thermalManager.hotend_max_target(0), []{ thermalManager.start_watching_hotend(0); });
  #if HAS_MULTI_HOTEND
    EDIT_ITEM_FAST_F(int3, F("Temp. E1"), &thermalManager.temp_hotend[1].target, 0, thermalManager.hotend_max_target(1), []{ thermalManager.start_watching_hotend(1); });
  #endif
  ACTION_ITEM_F(F("Extruder 0 aus"), []{ thermalManager.setTargetHotend(0, 0); });
  #if HAS_MULTI_HOTEND
    ACTION_ITEM_F(F("Extruder 1 aus"), []{ thermalManager.setTargetHotend(0, 1); });
  #endif
  ACTION_ITEM_F(F("Heizbett aus"), []{ thermalManager.setTargetBed(0); });
  #if HAS_MULTI_EXTRUDER
    if (!printingIsActive()) {
      GCODES_ITEM_F(F("Aktiver Extruder 0"), F("T0"));
      GCODES_ITEM_F(F("Aktiver Extruder 1"), F("T1"));
    }
  #endif
  GCODES_ITEM_F(F("Vorheizen PLA"), F(PRE1));
  GCODES_ITEM_F(F("Vorheizen ABS"), F(PRE2));
  ACTION_ITEM_F(F("Abkühlen"), []{ thermalManager.cooldown(); });
  #if ENABLED(FILAMENT_LOAD_UNLOAD_GCODES)
    if (!printingIsActive()) {
      GCODES_ITEM_F(F("Filament laden"), F("M701"));
      GCODES_ITEM_F(F("Filament entladen"), F("M702"));
    }
  #endif
  if (!printingIsActive()) {
    GCODES_ITEM_F(F("Laden bis DMS"), F("M3913"));      // RF Repetier M3913
    GCODES_ITEM_F(F("Kaltzug sanft"), F("M3914"));      // RF Repetier M3914 ("Max. 210 C/Soft")
  }
  EDIT_ITEM_FAST_F(int3, F("Fluss Mul."), &planner.flow_percentage[active_extruder], 10, 999, []{ planner.refresh_e_factor(active_extruder); });
  if (!printingIsActive()) GCODES_ITEM_F(F("Setze E Ursprung"), F("G92 E0"));
  END_MENU();
}

// ---- Lüfter -----------------------------------------------------------------------------------

static void menu_rf_fan() {
  START_MENU();
  BACK_ITEM_F(F("Hauptmenü"));
  m_u8 = thermalManager.fan_speed[0];
  EDIT_ITEM_FAST_F(percent, F("Lüfter"), &m_u8, 0, 255, []{ thermalManager.set_fan_speed(0, m_u8); });
  GCODES_ITEM_F(F("Lüfter aus"), F("M107"));
  GCODES_ITEM_F(F("Lüfter auf  25%"), F("M106 S64"));
  GCODES_ITEM_F(F("Lüfter auf  50%"), F("M106 S128"));
  GCODES_ITEM_F(F("Lüfter auf  75%"), F("M106 S191"));
  GCODES_ITEM_F(F("Lüfter auf 100%"), F("M106 S255"));
  END_MENU();
}

// ---- SD Karte ---------------------------------------------------------------------------------

#if HAS_MEDIA
  static void menu_rf_sd() {
    START_MENU();
    BACK_ITEM_F(F("Hauptmenü"));
    if (!printingIsActive() && card.isMounted()) SUBMENU_F(F("Drucke Datei"), menu_media);
    if (!card.isMounted()) GCODES_ITEM_F(F("Karte einlesen"), F("M21"));
    if (printingIsActive() && !printingIsPaused()) ACTION_ITEM_F(F("Druck pausieren"), ui.pause_print);
    if (printingIsPaused()) ACTION_ITEM_F(F("Druck fortsetzen"), ui.resume_print);
    if (printingIsActive()) SUBMENU_F(F("Druck abbrechen"), menu_rf_abort);
    RF_CANCEL_OBJECT_ITEM();
    END_MENU();
  }
#endif

// ---- Konfiguration ----------------------------------------------------------------------------

#if ENABLED(AUTO_BED_LEVELING_BILINEAR)
  static void menu_rf_zcal() {
    START_MENU();
    BACK_ITEM_F(F("Konfiguration"));
    if (!printingIsActive()) {
      GCODES_ITEM_F(F("Matrix Scan"), F("M3010"));
      GCODES_ITEM_F(F("Matrix Scan PLA"), F("M3010 S1"));
      GCODES_ITEM_F(F("Matrix Scan ABS"), F("M3010 S2"));
      GCODES_ITEM_F(F("Z-Offset-Scan"), F("M3900"));
      m_u8 = rf_zmatrix.active;
      EDIT_ITEM_F(uint8, F("Heizbett-Matrix"), &m_u8, 1, RF_ZMATRIX_SLOTS, []{ rf_zmatrix.select(m_u8); });
    }
    m_bool = planner.leveling_active;
    EDIT_ITEM_F(bool, F("Z-Kompensation"), &m_bool, []{ set_bed_leveling_enabled(m_bool); });
    #if HAS_HOME_OFFSET
      // RF Repetier static z offset: positive = more distance to the bed
      m_float = -home_offset.z;
      EDIT_ITEM_FAST_F(float43, F("Z Abstand"), &m_float, -2.0f, 2.0f, []{ set_home_offset(Z_AXIS, -m_float); });
    #endif
    END_MENU();
  }
#endif

static void menu_rf_sense() {
  START_MENU();
  BACK_ITEM_F(F("DMS Features"));
  EDIT_ITEM_FAST_F(int4, F("Level digits"), &rf.settings.sense_threshold, 0, 9999);
  EDIT_ITEM_FAST_F(uint16_3, F("Max um"), &rf.settings.sense_max_um, 0, 300);
  EDIT_ITEM_F(bool, F("AutoStart"), &rf.settings.sense_auto);
  m_bool = rf.sense_enabled;
  EDIT_ITEM_F(bool, F("Jetzt aktiv"), &m_bool, []{
    if (m_bool) rf.sense_enable(rf.sense_threshold_now(), rf.settings.sense_max_um, false); else rf.sense_disable();
  });
  END_MENU();
}

static void menu_rf_epause() {
  START_MENU();
  BACK_ITEM_F(F("DMS Features"));
  // 5 digits (RF Repetier default +-11000); Min is shown without the minus sign
  m_u16 = uint16_t(-rf.settings.pause_min);
  EDIT_ITEM_FAST_F(uint16_5, F("Min -digits"), &m_u16, 0, 16000, []{ rf.settings.pause_min = -int16_t(m_u16); });
  m_u16b = uint16_t(rf.settings.pause_max);
  EDIT_ITEM_FAST_F(uint16_5, F("Max digits"), &m_u16b, 0, 16000, []{ rf.settings.pause_max = int16_t(m_u16b); });
  END_MENU();
}

static void menu_rf_estop() {
  START_MENU();
  BACK_ITEM_F(F("DMS Features"));
  // RF Repetier M3076: no E steps, stop on Z moves outside these limits (default +-12500), 0/0 = off
  m_u16 = uint16_t(-rf.settings.estop_min);
  EDIT_ITEM_FAST_F(uint16_5, F("Min -digits"), &m_u16, 0, 32000, []{ rf.settings.estop_min = -int16_t(m_u16); });
  m_u16b = uint16_t(rf.settings.estop_max);
  EDIT_ITEM_FAST_F(uint16_5, F("Max digits"), &m_u16b, 0, 32000, []{ rf.settings.estop_max = int16_t(m_u16b); });
  END_MENU();
}

static void menu_rf_flowcmp() {
  START_MENU();
  BACK_ITEM_F(F("DMS Features"));
  // 5 digits (default 7700 / 11000 like RF Repetier)
  m_u16 = uint16_t(rf.settings.flow_min);
  EDIT_ITEM_FAST_F(uint16_5, F("Digit Min"), &m_u16, 0, 32000, []{ rf.settings.flow_min = int16_t(m_u16); });
  m_u16b = uint16_t(rf.settings.flow_max);
  EDIT_ITEM_FAST_F(uint16_5, F("Digit Max"), &m_u16b, 0, 32000, []{ rf.settings.flow_max = int16_t(m_u16b); });
  // only less flow / slower (0 = off)
  EDIT_ITEM_FAST_F(int8, F("dFlow %"), &rf.settings.flow_percent, -99, 0);
  EDIT_ITEM_FAST_F(int8, F("dFeed %"), &rf.settings.feed_percent, -90, 0);
  END_MENU();
}

static void menu_rf_dms() {
  START_MENU();
  BACK_ITEM_F(F("Konfiguration"));
  STATIC_ITEM_F(F(" DMS "), SS_LEFT, i16tostr4signrj(rf_loadcell.ok ? rf_loadcell.value() : 0));
  ui.refresh(LCDVIEW_CALL_REDRAW_NEXT);
  ACTION_ITEM_F(F("DMS nullen"), []{ if (rf_loadcell.ok) rf_loadcell.tare_offset = rf_loadcell.raw; });
  SUBMENU_F(F("SenseOffset"), menu_rf_sense);
  SUBMENU_F(F("Notfall Pause"), menu_rf_epause);
  SUBMENU_F(F("Digit Flow CMP"), menu_rf_flowcmp);
  EDIT_ITEM_F(bool, F("Digit Z CMP"), &rf.settings.digit_zcomp);
  SUBMENU_F(F("Not-Stopp Z/E"), menu_rf_estop);
  EDIT_ITEM_FAST_F(int4, F("Sonde digits"), &rf.settings.probe_trigger, 5, 5000);
  END_MENU();
}

// Hotend type like RF Repetier "Sens." (thermistor + PID), stored at once
static uint8_t hotend_e;
static void hotend_pick(const uint8_t t) {
  rf.set_hotend(hotend_e, t, true);
  save_now();
  ui.goto_previous_screen();
}
static void menu_rf_hotend_type() {
  START_MENU();
  BACK_ITEM_F(F("Temperaturen PID"));
  STATIC_ITEM_F(rf.hotend_name(rf.settings.hotend[hotend_e]), SS_LEFT);
  ACTION_ITEM_F(F("V1"),          []{ hotend_pick(RF_HOTEND_V1); });
  ACTION_ITEM_F(F("V2 Original"), []{ hotend_pick(RF_HOTEND_V2); });
  ACTION_ITEM_F(F("V3 NTC3950"),  []{ hotend_pick(RF_HOTEND_V3); });
  ACTION_ITEM_F(F("E3D 104GT2"),  []{ hotend_pick(RF_HOTEND_E3D); });
  END_MENU();
}

static void menu_rf_pid() {
  START_MENU();
  BACK_ITEM_F(F("Konfiguration"));
  if (!printingIsActive()) {
    SUBMENU_F(F(TERN(HAS_MULTI_HOTEND, "Hotend E0", "Hotend")), []{ hotend_e = 0; ui.goto_screen(menu_rf_hotend_type); });
    #if HAS_MULTI_HOTEND
      SUBMENU_F(F("Hotend E1"), []{ hotend_e = 1; ui.goto_screen(menu_rf_hotend_type); });
    #endif
    GCODES_ITEM_F(F("PID Extruder 0"), F("M303 E0 S210 C8 U1\nM500"));
    #if HAS_MULTI_HOTEND
      GCODES_ITEM_F(F("PID Extruder 1"), F("M303 E1 S210 C8 U1\nM500"));
    #endif
    GCODES_ITEM_F(F("PID Heizbett"), F("M303 E-1 S60 C8 U1\nM500"));
  }
  END_MENU();
}

static void apply_current() {
  for (uint8_t d = 0; d < RF_DRV_COUNT; ++d) rf_drv.set_current(d, rf.settings.drv_current[d]);
}

static void menu_rf_current() {
  START_MENU();
  BACK_ITEM_F(F("Konfiguration"));
  #define _CUR(L, D) EDIT_ITEM_F(uint16_4, F(L), &rf.settings.drv_current[D], 300, RF_DRV8711_CURRENT_LIMIT, apply_current)
  _CUR("Strom X mA", RF_DRV_X);
  _CUR("Strom Y mA", RF_DRV_Y);
  _CUR("Strom Z mA", RF_DRV_Z);
  _CUR("Strom E0 mA", RF_DRV_E0);
  #if HAS_MULTI_EXTRUDER
    _CUR("Strom E1 mA", RF_DRV_E1);
  #endif
  END_MENU();
}

// Mikroschritte wie RF Repetier (MicroStepXY / MicroStepsZ / MicroStepsE). Schritte/mm werden mitgerechnet,
// die Position bleibt. Dauerhaft erst mit "Einst. speichern" (M500).
static void ms_set_xy(const uint16_t ms) { rf.change_microsteps(RF_DRV_X, ms); rf.change_microsteps(RF_DRV_Y, ms); ui.go_back(); }
static void ms_set_z(const uint16_t ms)  { rf.change_microsteps(RF_DRV_Z, ms); ui.go_back(); }
static void ms_set_e(const uint16_t ms)  { rf.change_microsteps(RF_DRV_E0, ms); TERN_(DISTINCT_E_FACTORS, rf.change_microsteps(RF_DRV_E1, ms)); ui.go_back(); }

static void menu_rf_ms_xy() {
  START_MENU();
  BACK_ITEM_F(F("Mikroschritte"));
  ACTION_ITEM_F(F("XY 1/8"),  []{ ms_set_xy(8); });
  ACTION_ITEM_F(F("XY 1/16"), []{ ms_set_xy(16); });
  ACTION_ITEM_F(F("XY 1/32"), []{ ms_set_xy(32); });
  ACTION_ITEM_F(F("XY 1/64"), []{ ms_set_xy(64); });
  END_MENU();
}
static void menu_rf_ms_z() {
  START_MENU();
  BACK_ITEM_F(F("Mikroschritte"));
  ACTION_ITEM_F(F("Z 1/8"),  []{ ms_set_z(8); });
  ACTION_ITEM_F(F("Z 1/16"), []{ ms_set_z(16); });
  ACTION_ITEM_F(F("Z 1/32"), []{ ms_set_z(32); });
  END_MENU();
}
static void menu_rf_ms_e() {
  START_MENU();
  BACK_ITEM_F(F("Mikroschritte"));
  ACTION_ITEM_F(F("E 1/16"),  []{ ms_set_e(16); });
  ACTION_ITEM_F(F("E 1/32"),  []{ ms_set_e(32); });
  ACTION_ITEM_F(F("E 1/64"),  []{ ms_set_e(64); });
  ACTION_ITEM_F(F("E 1/128"), []{ ms_set_e(128); });
  END_MENU();
}
static void menu_rf_microsteps() {
  START_MENU();
  BACK_ITEM_F(F("Konfiguration"));
  STATIC_ITEM_F(F("XY 1/"), SS_LEFT, i16tostr3left(rf.settings.drv_microsteps[RF_DRV_X]));
  STATIC_ITEM_F(F("Z  1/"), SS_LEFT, i16tostr3left(rf.settings.drv_microsteps[RF_DRV_Z]));
  STATIC_ITEM_F(F("E  1/"), SS_LEFT, i16tostr3left(rf.settings.drv_microsteps[RF_DRV_E0]));
  if (!printingIsActive() && !planner.has_blocks_queued()) {
    SUBMENU_F(F("XY aendern"), menu_rf_ms_xy);
    SUBMENU_F(F("Z aendern"), menu_rf_ms_z);
    SUBMENU_F(F("E aendern"), menu_rf_ms_e);
  }
  ACTION_ITEM_F(F("Einst. speichern"), []{ settings.save(); });
  END_MENU();
}

// ---- Hotends ausrichten in Z (jeder Dual: RF1000, RF2000, RF2000 v2) --------------------------------
// Beide Hotends heiss auf das Bett legen: Bett 65 C, Hotends 220 C, 2 min durchheizen, Bett an die Duesen
// fahren, bis die tiefere aufliegt, das andere Hotend loesen und auf das Bett rutschen lassen, festziehen.

#if HAS_MULTI_HOTEND
  #define RF_HALIGN_BED      65
  #define RF_HALIGN_HOTEND  220
  #define RF_HALIGN_SOAK_MS 120000UL

  static millis_t halign_soak_end;   // 0 = Temperaturen noch nicht erreicht
  static int16_t halign_dms0;
  static char halign_b[3][12];

  static void menu_rf_halign_heat();
  static void menu_rf_halign_touch();
  static void menu_rf_halign_fix();
  static void menu_rf_halign_done();

  static void halign_abort() {
    thermalManager.cooldown();
    if (axis_is_trusted(Z_AXIS)) queue.inject(F("G91\nG1 Z10 F300\nG90"));
    ui.return_to_status();
  }

  static bool halign_ok(const celsius_float_t t, const celsius_t target) { return target > 0 && t >= target - 2; }
  static bool halign_hot() {
    return halign_ok(thermalManager.degBed(), thermalManager.degTargetBed())
        && halign_ok(thermalManager.degHotend(0), thermalManager.degTargetHotend(0))
        && halign_ok(thermalManager.degHotend(1), thermalManager.degTargetHotend(1));
  }

  static const char* halign_temp(char * const b, const celsius_float_t t, const celsius_t target) {
    sprintf_P(b, PSTR("%3i/%3i"), int(t + 0.5f), int(target));
    return b;
  }

  static void halign_start() {
    if (printingIsActive()) return;
    halign_soak_end = 0;
    thermalManager.setTargetBed(RF_HALIGN_BED);
    thermalManager.setTargetHotend(RF_HALIGN_HOTEND, 0);
    thermalManager.setTargetHotend(RF_HALIGN_HOTEND, 1);
    // Mitte zwischen beiden Duesen ueber der Bettmitte (T0 ist der Bezug, T1 sitzt um den Versatz rechts)
    static char cmd[64];
    const int16_t cx = int16_t((float(X_BED_SIZE) - hotend_offset[1].x) * 0.5f), cy = int16_t(float(Y_MAX_POS) * 0.5f);
    sprintf_P(cmd, PSTR("T0\nG28\nG1 Z10 F600\nG1 X%i Y%i F6000"), cx, cy);
    queue.inject(cmd);
    ui.goto_screen(menu_rf_halign_heat);
  }

  // 1: Erklaerung und Start
  static void menu_rf_halign() {
    START_MENU();
    BACK_ITEM_F(F("Konfiguration"));
    STATIC_ITEM_F(F("Hotends in Z: 1/5"), SS_INVERT);
    STATIC_ITEM_F(F("Beide Düsen gleich"), SS_LEFT);
    STATIC_ITEM_F(F("lang machen (Z)."), SS_LEFT);
    STATIC_ITEM_F(F("Bett leer machen."), SS_LEFT);
    STATIC_ITEM_F(F("Inbusschlüssel da?"), SS_LEFT);
    STATIC_ITEM_F(F("Start: Home, Mitte,"), SS_LEFT);
    STATIC_ITEM_F(F("Bett 65 Hotends 220"), SS_LEFT);
    if (!printingIsActive()) ACTION_ITEM_F(F("Start"), halign_start);
    END_MENU();
  }

  // 2: Aufheizen und 2 Minuten durchheizen
  static void menu_rf_halign_heat() {
    ui.defer_status_screen();   // nicht nach LCD_TIMEOUT_TO_STATUS (60 s) zum Status springen
    if (halign_hot() && !halign_soak_end) halign_soak_end = millis() + RF_HALIGN_SOAK_MS;
    const bool soaked = halign_soak_end && ELAPSED(millis(), halign_soak_end);
    START_MENU();
    STATIC_ITEM_F(F("2/5 Aufheizen"), SS_INVERT);
    STATIC_ITEM_F(F("Bett "), SS_LEFT, halign_temp(halign_b[0], thermalManager.degBed(), thermalManager.degTargetBed()));
    STATIC_ITEM_F(F("E0   "), SS_LEFT, halign_temp(halign_b[1], thermalManager.degHotend(0), thermalManager.degTargetHotend(0)));
    STATIC_ITEM_F(F("E1   "), SS_LEFT, halign_temp(halign_b[2], thermalManager.degHotend(1), thermalManager.degTargetHotend(1)));
    if (!halign_soak_end)
      STATIC_ITEM_F(F("heizt auf ..."), SS_LEFT);
    else if (!soaked) {
      const uint16_t s = uint16_t((halign_soak_end - millis()) / 1000UL);
      sprintf_P(halign_b[0], PSTR("%u:%02u min"), s / 60, s % 60);
      STATIC_ITEM_F(F("Durchheizen "), SS_LEFT, halign_b[0]);
    }
    else
      STATIC_ITEM_F(F("durchgeheizt"), SS_LEFT);
    if (soaked) ACTION_ITEM_F(F("Weiter"), []{ halign_dms0 = rf_loadcell.ok ? rf_loadcell.value() : 0; ui.goto_screen(menu_rf_halign_touch); });
    ACTION_ITEM_F(F("Abbrechen"), halign_abort);
    END_MENU();
    ui.refresh(LCDVIEW_CALL_REDRAW_NEXT);
  }

  // 3: Bett an die Duesen fahren, bis die tiefere aufliegt (wie die Z-Tasten, auch unter Z 0)
  #define _HALIGN_JOG(L, D) ACTION_ITEM_F(F(L), []{ rf.jog(Z_AXIS, D, ABS(D) >= 1.0f ? 5.0f : 1.0f); })
  static void menu_rf_halign_touch() {
    ui.defer_status_screen();   // nicht nach LCD_TIMEOUT_TO_STATUS (60 s) zum Status springen
    START_MENU();
    STATIC_ITEM_F(F("3/5 Bett annähern"), SS_INVERT);
    STATIC_ITEM_F(F("Z   "), SS_LEFT, ftostr42_52(current_position.z));
    STATIC_ITEM_F(F("DMS "), SS_LEFT, i16tostr4signrj(rf_loadcell.ok ? rf_loadcell.value() - halign_dms0 : 0));
    STATIC_ITEM_F(F("Bis die tiefere Düse"), SS_LEFT);
    STATIC_ITEM_F(F("das Bett berührt"), SS_LEFT);
    STATIC_ITEM_F(F("(DMS steigt). Auch"), SS_LEFT);
    STATIC_ITEM_F(F("Z-Tasten gehen."), SS_LEFT);
    _HALIGN_JOG("näher 1 mm",    -1.0f);
    _HALIGN_JOG("näher 0,1 mm",  -0.1f);
    _HALIGN_JOG("näher 0,05 mm", -0.05f);
    _HALIGN_JOG("näher 0,01 mm", -0.01f);
    _HALIGN_JOG("weg 0,1 mm",      0.1f);
    _HALIGN_JOG("weg 1 mm",        1.0f);
    ACTION_ITEM_F(F("Liegt auf: weiter"), []{ ui.goto_screen(menu_rf_halign_fix); });
    ACTION_ITEM_F(F("Abbrechen"), halign_abort);
    END_MENU();
    ui.refresh(LCDVIEW_CALL_REDRAW_NEXT);
  }

  // 4: anderes Hotend loesen, auf das Bett rutschen lassen, festziehen
  static void menu_rf_halign_fix() {
    ui.defer_status_screen();   // nicht nach LCD_TIMEOUT_TO_STATUS (60 s) zum Status springen
    START_MENU();
    STATIC_ITEM_F(F("4/5 Ausrichten"), SS_INVERT);
    STATIC_ITEM_F(F("VORSICHT: HEISS!"), SS_LEFT);
    STATIC_ITEM_F(F("Klemmschraube des"), SS_LEFT);
    STATIC_ITEM_F(F("oberen Hotends"), SS_LEFT);
    STATIC_ITEM_F(F("lösen. Es rutscht"), SS_LEFT);
    STATIC_ITEM_F(F("auf das Bett wie"), SS_LEFT);
    STATIC_ITEM_F(F("das erste. Beide"), SS_LEFT);
    STATIC_ITEM_F(F("liegen auf: wieder"), SS_LEFT);
    STATIC_ITEM_F(F("fest anziehen."), SS_LEFT);
    ACTION_ITEM_F(F("Fest: weiter"), []{ ui.goto_screen(menu_rf_halign_done); });
    ACTION_ITEM_F(F("Abbrechen"), halign_abort);
    END_MENU();
  }

  // 5: Bett absenken, Heizungen aus, nachkalibrieren
  static void menu_rf_halign_done() {
    ui.defer_status_screen();   // nicht nach LCD_TIMEOUT_TO_STATUS (60 s) zum Status springen
    START_MENU();
    STATIC_ITEM_F(F("5/5 Fertig"), SS_INVERT);
    ACTION_ITEM_F(F("Bett 10mm absenken"), []{ queue.inject(F("G91\nG1 Z10 F300\nG90")); });
    ACTION_ITEM_F(F("Heizungen aus"), []{ thermalManager.cooldown(); });
    STATIC_ITEM_F(F("Danach Matrix Scan"), SS_LEFT);
    STATIC_ITEM_F(F("(M3010) und Z"), SS_LEFT);
    STATIC_ITEM_F(F("Abstand prüfen."), SS_LEFT);
    ACTION_ITEM_F(F("Schließen"), []{ ui.return_to_status(); });
    END_MENU();
  }
#endif

// ---- Druckende: Z mit den Tasten verstellt, als neuen Z-Offset speichern? ----
static float rf_zo_pending;
static char rf_zo_txt[12];
void Renkforce::ask_zoffset_save(const float mm) {
  rf_zo_pending = mm;
  SERIAL_ECHOLNPGM("Z im Druck mit den Tasten um ", mm, " mm verstellt. Am Display speichern oder verwerfen.");
  dtostrf(mm, 1, 3, rf_zo_txt);
  if (mm > 0) { memmove(rf_zo_txt + 1, rf_zo_txt, strlen(rf_zo_txt) + 1); rf_zo_txt[0] = '+'; }
  strcat(rf_zo_txt, " mm");
  ui.goto_screen([]{
    MenuItem_confirm::select_screen(
      F("Ja"), F("Nein"),   // kurz: passt auch auf das RF1000-Display (16 Zeichen) neben die Frage
      []{ rf.zoffset_apply(rf_zo_pending); ui.return_to_status(); },
      []{ LCD_MESSAGE_F("Z-Offset nicht gespeichert"); ui.return_to_status(); },
      F("Z im Druck "), rf_zo_txt, F(" als Z-Offset speichern?")
    );
  });
}

// ---- Filament und Duese je Extruder (EEPROM, M3931). Klon-Druck nur, wenn beide gleich sind ----
static uint8_t filnoz_e;
static char filnoz_txt[EXTRUDERS][12];
static const char* filnoz_line(const uint8_t e) {
  char f[8], d[8];
  dtostrf(rf.filament_dia(e), 1, 2, f);
  dtostrf(rf.nozzle_dia(e), 1, 1, d);
  sprintf_P(filnoz_txt[e], PSTR("%s/%s"), f, d);
  return filnoz_txt[e];
}
static void filnoz_done() { rf.clone_check(); save_now(); ui.goto_previous_screen(); }
static void fil_pick(const float mm) { rf.set_filament(filnoz_e, mm); filnoz_done(); }
static void noz_pick(const float mm) { rf.set_nozzle(filnoz_e, mm); filnoz_done(); }
static void menu_rf_filament_pick() {
  static char now[8];
  dtostrf(rf.filament_dia(filnoz_e), 1, 2, now);
  START_MENU();
  BACK_ITEM_F(F("Filament/Düse"));
  STATIC_ITEM_F(F("Jetzt: "), SS_LEFT, now);
  ACTION_ITEM_F(F("1.75 mm"), []{ fil_pick(1.75f); });
  ACTION_ITEM_F(F("2.85 mm"), []{ fil_pick(2.85f); });
  ACTION_ITEM_F(F("3.00 mm"), []{ fil_pick(3.00f); });
  END_MENU();
}
static void menu_rf_nozzle_pick() {
  static char now[8];
  dtostrf(rf.nozzle_dia(filnoz_e), 1, 1, now);
  START_MENU();
  BACK_ITEM_F(F("Filament/Düse"));
  STATIC_ITEM_F(F("Jetzt: "), SS_LEFT, now);
  ACTION_ITEM_F(F("0.2 mm"), []{ noz_pick(0.2f); });
  ACTION_ITEM_F(F("0.3 mm"), []{ noz_pick(0.3f); });
  ACTION_ITEM_F(F("0.4 mm"), []{ noz_pick(0.4f); });
  ACTION_ITEM_F(F("0.5 mm"), []{ noz_pick(0.5f); });
  ACTION_ITEM_F(F("0.6 mm"), []{ noz_pick(0.6f); });
  ACTION_ITEM_F(F("0.8 mm"), []{ noz_pick(0.8f); });
  ACTION_ITEM_F(F("1.0 mm"), []{ noz_pick(1.0f); });
  END_MENU();
}
static void menu_rf_filnoz() {
  START_MENU();
  BACK_ITEM_F(F("Konfiguration"));
  STATIC_ITEM_F(F("T0 Fil/Düse "), SS_LEFT, filnoz_line(0));
  #if HAS_MULTI_EXTRUDER
    STATIC_ITEM_F(F("T1 Fil/Düse "), SS_LEFT, filnoz_line(1));
  #endif
  if (!printingIsActive()) {
    SUBMENU_F(F(TERN(HAS_MULTI_EXTRUDER, "Filament T0", "Filament")), []{ filnoz_e = 0; ui.goto_screen(menu_rf_filament_pick); });
    SUBMENU_F(F(TERN(HAS_MULTI_EXTRUDER, "Düse T0", "Düse")),         []{ filnoz_e = 0; ui.goto_screen(menu_rf_nozzle_pick); });
    #if HAS_MULTI_EXTRUDER
      SUBMENU_F(F("Filament T1"), []{ filnoz_e = 1; ui.goto_screen(menu_rf_filament_pick); });
      SUBMENU_F(F("Düse T1"),     []{ filnoz_e = 1; ui.goto_screen(menu_rf_nozzle_pick); });
      if (!rf.clone_allowed())
        ACTION_ITEM_F(F("T1 wie T0 setzen"), []{
          rf.settings.filament[1] = rf.settings.filament[0];
          rf.settings.nozzle[1] = rf.settings.nozzle[0];
          save_now(); ui.refresh();
        });
    #endif
  }
  #if HAS_MULTI_EXTRUDER
    if (rf.clone_allowed()) STATIC_ITEM_F(F("Klon-Druck möglich"), SS_LEFT);
    else                    STATIC_ITEM_F(F("Klon: gesperrt"), SS_LEFT);
  #endif
  END_MENU();
}

// ---- Klon-Druck (Dual): beide Hotends drucken dasselbe Teil, T1 faehrt fest um den Versatz daneben ----
#if ENABLED(MULTI_NOZZLE_DUPLICATION)
  static void rf_clone_set(const bool on) {
    if (printingIsActive()) return;
    planner.synchronize();
    if (on && active_extruder != 0) tool_change(0);
    duplication_e_mask = 0x03;
    set_duplication_enabled(on);
    rf.sense_clone_changed();
    // T1 folgt T0 (M104/M109 setzen danach beide), beim Ausschalten T1 aus
    thermalManager.setTargetHotend(on ? thermalManager.degTargetHotend(0) : 0, 1);
    if (on) LCD_MESSAGE_F("Klon-Druck an"); else LCD_MESSAGE_F("Klon-Druck aus");
  }

  // Vor dem Einschalten: T1 bekommt die Schritte von T0. Das passt nur bei gleicher Duese und gleichem
  // Filament links und rechts, sonst foerdert T1 falsch viel. Verglichen werden die Werte im Menue Filament/Duese.
  static void menu_rf_clone_confirm() {
    START_MENU();
    STATIC_ITEM_F(F("Nur bei gleicher"), SS_LEFT);
    STATIC_ITEM_F(F("Düse+gleichem"), SS_LEFT);
    STATIC_ITEM_F(F("Filament L und R"), SS_LEFT);
    STATIC_ITEM_F(F("Sonst druckt T1"), SS_LEFT);
    STATIC_ITEM_F(F("nicht richtig."), SS_LEFT);
    STATIC_ITEM_F(F("Hotends in Z"), SS_LEFT);
    STATIC_ITEM_F(F("ausgerichtet?"), SS_LEFT);
    ACTION_ITEM_F(F("Ja, einschalten"), []{ rf_clone_set(true); ui.go_back(); });
    BACK_ITEM_F(F("Abbrechen"));
    END_MENU();
  }

  // Config mit verschiedener Duese oder verschiedenem Filament: erklaeren, warum es keinen Klon-Druck gibt
  static void menu_rf_clone_locked() {
    START_MENU();
    BACK_ITEM_F(F("Konfiguration"));
    STATIC_ITEM_F(F("Klon-Druck geht"), SS_LEFT);
    STATIC_ITEM_F(F("nur bei gleicher"), SS_LEFT);
    STATIC_ITEM_F(F("Düse+gleichem"), SS_LEFT);
    STATIC_ITEM_F(F("Filament L und R"), SS_LEFT);
    STATIC_ITEM_F(F("T0 "), SS_LEFT, filnoz_line(0));
    STATIC_ITEM_F(F("T1 "), SS_LEFT, filnoz_line(1));
    SUBMENU_F(F("Filament/Düse"), menu_rf_filnoz);
    END_MENU();
  }
#endif

static void menu_rf_config() {
  START_MENU();
  BACK_ITEM_F(F("Hauptmenü"));
  #if ENABLED(AUTO_BED_LEVELING_BILINEAR)
    SUBMENU_F(F("Z Kalibrierung"), menu_rf_zcal);
  #endif
  #if HAS_MULTI_HOTEND
    if (!printingIsActive()) SUBMENU_F(F("Hotends ausrichten"), menu_rf_halign);
  #endif
  #if ENABLED(MULTI_NOZZLE_DUPLICATION)
    // Verschiedenes Filament oder verschiedene Duese links/rechts: kein Klon-Druck (T1 bekaeme die Schritte von T0)
    if (!printingIsActive()) {
      if (!RF_CLONE_ALLOWED())          SUBMENU_F(F("Klon: gesperrt"), menu_rf_clone_locked);
      else if (extruder_duplication_enabled) ACTION_ITEM_F(F("Klon-Druck: an"), []{ rf_clone_set(false); });
      else                              SUBMENU_F(F("Klon-Druck: aus"), menu_rf_clone_confirm);
    }
  #endif
  SUBMENU_F(F("Filament/Düse"), menu_rf_filnoz);
  SUBMENU_F(F("DMS Features"), menu_rf_dms);
  SUBMENU_F(F("Temperaturen PID"), menu_rf_pid);
  EDIT_ITEM_FAST_F(float5_25, F("Beschleunigung"), &planner.settings.acceleration, 25, 5000);
  m_float = planner.settings.max_feedrate_mm_s[X_AXIS];
  EDIT_ITEM_FAST_F(float3, F("Max v mm/s"), &m_float, 10, 300, []{
    planner.settings.max_feedrate_mm_s[X_AXIS] = planner.settings.max_feedrate_mm_s[Y_AXIS] = m_float;
  });
  SUBMENU_F(F("Motorstrom"), menu_rf_current);
  SUBMENU_F(F("Mikroschritte"), menu_rf_microsteps);
  #if PIN_EXISTS(RF_RGB_R)
    SUBMENU_F(F("RGB Licht"), menu_rf_rgb);
  #endif
  m_u8 = rf.settings.case_fan_mode;
  EDIT_ITEM_F(uint8, F("Gehäusel. 0A 1E 2A"), &m_u8, 0, 2, []{ rf.set_case_fan_mode(m_u8); });
  EDIT_ITEM_F(bool, F("Tastenton"), &rf.settings.key_tone, []{ rf_key_tone = rf.settings.key_tone; ui.chirp(); });
  EDIT_ITEM_F(bool, F("Melodie Ende"), &rf.settings.melody, []{ if (rf.settings.melody) rf.play_melody(true); });
  #if PIN_EXISTS(RF_FET1)
    {
      static bool f1, f2;
      f1 = READ(RF_FET1_PIN); f2 = READ(RF_FET2_PIN);
      EDIT_ITEM_F(bool, F("X42 Mosfet1"), &f1, []{ rf.set_output(1, f1); });
      EDIT_ITEM_F(bool, F("X44 Mosfet2"), &f2, []{ rf.set_output(2, f2); });
    }
  #endif
  #if PIN_EXISTS(RF_OUTPUT_230V)
    m_bool = READ(RF_OUTPUT_230V_PIN);
    EDIT_ITEM_F(bool, F("230V Ausgang"), &m_bool, []{ rf.set_output(0, m_bool); });
  #endif
  ACTION_ITEM_F(F("Einst. speichern"), []{ settings.save(); });
  SUBMENU_F(F("Werkseinstellungen"), menu_rf_defaults);
  END_MENU();
}

// ---- Hauptmenü --------------------------------------------------------------------------------

void menu_renkforce() {
  START_MENU();
  BACK_ITEM_F(F("Info Seiten"));
  SUBMENU_F(F("Schnelleinstellung"), menu_rf_quick);
  SUBMENU_F(F("Position"), menu_rf_position);
  SUBMENU_F(F("Pause Position"), menu_rf_pausepos);
  SUBMENU_F(F("Extruder"), menu_rf_extruder);
  SUBMENU_F(F("Lüfter"), menu_rf_fan);
  #if HAS_MEDIA
    SUBMENU_F(F("SD Karte"), menu_rf_sd);
  #endif
  SUBMENU_F(F("Konfiguration"), menu_rf_config);
  END_MENU();
}

#endif // RENKFORCE_RF && HAS_MARLINUI_MENU
