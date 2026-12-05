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
 * DMS tools of the RF Repetier firmware (RF.cpp, Nibbels):
 *
 *  M3912 [S P E F I Y]  start line: lines along the front of the bed, flow / speed follow the load cell
 *                       (S..P digits, default 1500..4500), E 10..30 (filament per 200 mm line, default 20,
 *                       Repetier values for 2.85 mm), F 5..50 mm/s (15), I 1..5 lines (2), Y position (23).
 *                       The Continue key skips the rest of the line and goes on with the print.
 *  M3913 [F P]          load filament: extrude in small steps until the load cell shows P digits (default 2000)
 *                       or 65 mm are through. F 1..50 mm/s (1). Pause or Continue key aborts.
 *  M3914 [P]            cold pull: hotend to 90 C, pull slowly, the speed rises with the way. When the force
 *                       exceeds P digits (default 4000) the temperature rises a bit and it pulls again,
 *                       up to 240 C. At most 100 mm. Hotend off at the end. Pause or Continue key aborts.
 */

#include "../../inc/MarlinConfig.h"

#if ENABLED(RENKFORCE_RF)

#include "renkforce.h"
#include "../../MarlinCore.h"
#include "../../module/planner.h"
#include "../../module/motion.h"
#include "../../module/temperature.h"
#include "../../lcd/marlinui.h"
#include "../../libs/buzzer.h"
#include "../../gcode/parser.h"

namespace {
  // keep only a few short moves in the planner, so the load cell and the keys act at once
  void wait_room(const uint8_t n=3) { while (planner.movesplanned() > n) idle(); }

  void e_zero() { current_position.e = 0; sync_plan_position_e(); }   // G92 E0

  void sleep_ms(const millis_t t) { const millis_t end = millis() + t; while (PENDING(millis(), end)) idle(); }
}

//
// M3912 - start line (RF Repetier FEATURE_STARTLINE)
//
void Renkforce::start_line() {
  planner.synchronize();
  if (axes_should_home() || !planner.leveling_active) {
    SERIAL_ECHOLNPGM("M3912: erst referenzieren (G28) und Z-Kompensation an (M3001)");
    return;
  }
  SERIAL_ECHOLNPGM("Startlinie");

  int16_t lo = 1500, hi = 4500;
  if (parser.seenval('S') && parser.seenval('P')) {
    lo = ABS(parser.intval('S')); hi = ABS(parser.intval('P'));
    if (lo > hi) { const int16_t t = lo; lo = hi; hi = t; }
    NOLESS(lo, 500);
    NOLESS(hi, lo);
  }
  const uint8_t extrusion = constrain(parser.intval('E', 20), 10, 30),
                lines     = constrain(parser.intval('I', 2), 1, 5);
  const feedRate_t fr     = constrain(parser.intval('F', 15), 5, 50);

  // dual: T1 starts right of its offset; the line never runs over the X end
  const uint8_t ex = active_extruder;
  const float t1_off = TERN0(HAS_MULTI_EXTRUDER, hotend_offset[1].x);
  const float len = float(X_MAX_POS) - 2 * 15.0f - t1_off;
  float x = 15.0f + (ex ? t1_off : 0.0f);
  float y = 23.0f + ex;   // T1 not on top of the line of T0
  if (parser.seenval('Y')) y = constrain(parser.value_float(), 0.0f, float(Y_MAX_POS) * 0.5f);
  const float slope_y = ENABLED(HAS_MULTI_EXTRUDER) ? 5.0f : 0.0f;   // Repetier: diagonal only on a dual

  // E values of Repetier are mm of 2.85 mm filament: same volume for other filaments
  const float dia = ex ? float(RF_FILAMENT_DIA_T1) : float(RF_FILAMENT_DIA);
  const float e_line = extrusion * len / 200.0f * sq(float(RF_STARTLINE_REF_DIA) / dia);

  // Repetier: flow compensation substituted for the line (M3911 S-75 F-90 L<S> H<P>)
  const int16_t s_min = settings.flow_min, s_max = settings.flow_max;
  const int8_t s_flow = settings.flow_percent, s_feed = settings.feed_percent;
  settings.flow_min = lo; settings.flow_max = hi;
  settings.flow_percent = -75; settings.feed_percent = -90;

  e_zero();
  const feedRate_t fr_xy = _MIN(homing_feedrate(X_AXIS), homing_feedrate(Y_AXIS));
  do_blocking_move_to(x, y, float(RF_STARTLINE_Z), fr_xy);

  constexpr float seg = 2.0f;   // mm per piece (flow and speed can change between the pieces)
  bool skipped = false;
  const bool in_print = printingIsActive();
  for (uint8_t i = 1; i <= lines && !skipped; ++i) {
    const float x0 = x, y0 = y, e0 = current_position.e;
    const int8_t dir = (i & 1) ? 1 : -1;
    const float x1 = x0 + dir * len, y1 = y0 + dir * slope_y;
    const uint16_t n = uint16_t(len / seg) + 1;
    for (uint16_t k = 1; k <= n; ++k) {
      if (!READ(RF_KEY_CONTINUE_PIN)) { skipped = true; break; }   // Repetier: Play key skips the line
      if (in_print && !printingIsActive()) { skipped = true; break; }   // print aborted
      const float f = float(k) / n;
      current_position.set(x0 + (x1 - x0) * f, y0 + (y1 - y0) * f);
      current_position.e = e0 + e_line * f;
      line_to_current_position(fr);
      wait_room();
    }
    x = x1; y = y1;
    y += 1.5f + (EXTRUDERS - 1);   // next line, +1 mm for each extruder
    if (!skipped) { current_position.y = y; line_to_current_position(homing_feedrate(Y_AXIS)); }
  }
  planner.synchronize();
  if (skipped) { SERIAL_ECHOLNPGM("Startlinie uebersprungen"); BUZZ(300, 2000); }

  settings.flow_min = s_min; settings.flow_max = s_max;
  settings.flow_percent = s_flow; settings.feed_percent = s_feed;
  flow_reset();   // Repetier: speed and flow 100 % at once, fast to the start of the print
  e_zero();
}

//
// M3913 - load filament until the load cell reacts (RF Repetier)
//
void Renkforce::load_filament() {
  planner.synchronize();
  const uint8_t ex = active_extruder;
  if (thermalManager.tooColdToExtrude(ex)) { SERIAL_ECHOLNPGM("M3913: Duese zu kalt"); LCD_MESSAGE_F("Duese zu kalt"); return; }
  if (rf_loadcell.tare()) return;   // zero point; error message comes from tare()

  const feedRate_t fr = constrain(parser.intval('F', 1), 1, 50);
  const int16_t max_p = constrain(ABS(parser.intval('P', 2000)), 0, 20000);
  constexpr float max_e = 65.0f, step = 0.05f;   // Repetier: 65 mm (about the hotend length), steps 0.02 mm

  SERIAL_ECHOLNPGM("Filament laden bis ", max_p, " digits");
  LCD_MESSAGE_F("Filament laden");
  e_zero();
  FSTR_P result = F("Filament: max. Laenge");
  while (current_position.e < max_e) {
    if (ABS(rf_loadcell.value()) > max_p) { result = F("Filament ist da"); break; }
    if (abort_key()) { result = F("Abbruch per Taste"); BUZZ(300, 1000); break; }
    current_position.e += step;
    line_to_current_position(fr);
    wait_room();
  }
  planner.synchronize();
  SERIAL_ECHOLNF(result);
  SERIAL_ECHOLNPGM("  ", current_position.e, " mm, DMS ", rf_loadcell.value());
  ui.set_status(result);
  e_zero();
}

//
// M3914 - cold pull, gently (RF Repetier)
//
void Renkforce::cold_pull() {
  planner.synchronize();
  const uint8_t ex = active_extruder;
  const int16_t max_f = constrain(ABS(parser.intval('P', 4000)), 0, settings.pause_max ? settings.pause_max : 11000);
  constexpr float max_len = 100.0f;   // Repetier: at most 10 cm

  float t = RF_COLDPULL_MIN_TEMP;
  SERIAL_ECHOLNPGM("Kaltzug: Hotend auf ", int(t), " C");
  LCD_MESSAGE_F("Kaltzug: abkuehlen");
  thermalManager.setTargetHotend(celsius_t(t), ex);
  thermalManager.wait_for_hotend(ex, false);   // also wait for cooling down

  #if ENABLED(PREVENT_COLD_EXTRUSION)
    const bool cold_save = thermalManager.allow_cold_extrude;
    thermalManager.allow_cold_extrude = true;   // pulling below EXTRUDE_MINTEMP is the point
  #endif

  if (!rf_loadcell.tare()) {
    e_zero();
    float e = 0, fr = 0.3f;
    uint8_t retry = 5;
    bool stop = false;
    while (!stop && t < RF_COLDPULL_MAX_TEMP && ABS(e) < max_len) {
      LCD_MESSAGE_F("Kaltzug");
      sleep_ms(2000);
      while (ABS(e) < max_len) {
        if (ABS(rf_loadcell.value()) > max_f) { t += 3.33f; break; }   // stuck: a bit warmer
        if (abort_key()) { stop = true; BUZZ(300, 1000); break; }
        e -= 0.05f;
        const float d = ABS(e);
        fr = 0.3f + (d > 5 ? _MIN((d - 5) * 0.2f, 1.0f) : 0) + (d > 10 ? (d - 10) * 2.0f : 0);   // speeds up with the way
        NOMORE(fr, 20.0f);
        current_position.e = e;
        line_to_current_position(fr);
        wait_room();
      }
      planner.synchronize();
      if (stop) break;
      if (t > thermalManager.degTargetHotend(ex) && ABS(e) < 10.0f) {
        // not out yet: warmer and pull again
        SERIAL_ECHOLNPGM("Kaltzug: haengt bei ", e, " mm, Hotend ", int(t), " C");
        thermalManager.setTargetHotend(celsius_t(t), ex);
        thermalManager.wait_for_hotend(ex);
      }
      else if (ABS(e) >= 10.0f && ABS(e) < max_len && !retry--) {
        SERIAL_ECHOLNPGM("Kaltzug: haengt bei ", e, " mm, Abbruch");
        BUZZ(500, 500);
        break;
      }
    }
    SERIAL_ECHOLNPGM("Kaltzug fertig: ", e, " mm, Hotend max ", int(t), " C");
    LCD_MESSAGE_F("Kaltzug fertig");
  }

  thermalManager.setTargetHotend(0, ex);
  TERN_(PREVENT_COLD_EXTRUSION, thermalManager.allow_cold_extrude = cold_save);
  e_zero();
}

#endif // RENKFORCE_RF
