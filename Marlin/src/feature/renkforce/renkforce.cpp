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

#include "../../inc/MarlinConfig.h"

#if ENABLED(RENKFORCE_RF)

#include "renkforce.h"
#include "../../MarlinCore.h"
#include "../../module/planner.h"
#include "../../module/stepper.h"
#include "../../module/motion.h"
#include "../../module/temperature.h"
#include "../../gcode/gcode.h"
#include "../../gcode/queue.h"
#include "../../lcd/marlinui.h"
#include "../babystep.h"
#include "../bedlevel/bedlevel.h"
#include "../../module/endstops.h"
#include "../../module/settings.h"
#include "../../libs/buzzer.h"
#if ENABLED(CASE_LIGHT_ENABLE)
  #include "../caselight.h"
#endif
#if ENABLED(ADVANCED_PAUSE_FEATURE)
  #include "../pause.h"
#endif
#if HAS_MEDIA
  #include "../../sd/cardreader.h"
#endif
#if ENABLED(HOST_ACTION_COMMANDS)
  #include "../host_actions.h"
#endif

Renkforce rf;

rf_settings_t Renkforce::settings;
bool Renkforce::ready; // = false
bool Renkforce::sense_enabled;
int16_t Renkforce::sense_thr;
bool Renkforce::sense_thr_auto;
float Renkforce::sense_offset;
float Renkforce::dyn_flow = 1.0f, Renkforce::dyn_feed = 1.0f;
int16_t Renkforce::digit_zcomp_digits;
volatile bool rf_e_skip;   // read by the stepper ISR (E_APPLY_STEP, advance ISR)
bool rf_key_tone = true;   // MarlinUI::chirp() (marlinui.h)

namespace {
  // ---- state that does not need to be visible outside -------------------------------------
  bool was_printing;

  // keys
  enum : uint8_t { K_Z_UP, K_Z_DOWN, K_E_REV, K_E_FWD, K_PAUSE, K_CONT, K_COUNT };
  uint8_t key_state, key_raw_last;            // debounced state / last raw read
  millis_t key_next_ms, key_down_ms[K_COUNT];
  bool key_holding[K_COUNT];
  bool jogging;                               // our own moves are in the planner
  bool z_driving, z_endstops;                 // Z key held: bed moves until the key is released
  bool zo_dirty;                              // Z offset changed by the keys, save after the print
  float key_babystep_mm;                      // Z babysteps of the keys during this print (+ = nozzle away from the bed)

  // sense offset
  int32_t sense_steps;                        // babysteps applied so far
  float sense_sum, sense_n, sense_last, sense_reported;
  uint16_t sense_samples, sense_over;
  int16_t sense_force_max;
  bool sense_done, sense_max_reported;

  // emergency pause
  int16_t ep_buf[RF_EMERGENCY_PAUSE_SAMPLES];
  uint8_t ep_count, ep_index;
  bool ep_pending;
  millis_t ep_pending_ms;

  // flow compensation
  millis_t flow_next_ms;
  int16_t flow_buf[4];
  uint8_t flow_count, flow_index;
  int16_t flow_set_pct = 100, feed_set_pct = 100;   // what we wrote last
  int16_t user_flow_pct = 100, user_feed_pct = 100;

  // digit Z compensation (RF Repetier: sum of 4, then 3/4 of it kept)
  int32_t dz_sum;
  uint8_t dz_n;

  // emergency stop Z/E
  int16_t estop_last;
  bool estop_active;

  // case fan
  millis_t fan_off_ms;
  bool fan_on;

  bool printing_now() {
    return printingIsActive() && !printingIsPaused() && !TERN0(ADVANCED_PAUSE_FEATURE, did_pause_print);
  }

  bool all_homed_xyz() { return !axes_should_home(); }

  uint8_t read_keys() {
    uint8_t k = 0;
    if (!READ(RF_KEY_Z_UP_PIN))     SBI(k, K_Z_UP);
    if (!READ(RF_KEY_Z_DOWN_PIN))   SBI(k, K_Z_DOWN);
    if (!READ(RF_KEY_E_REV_PIN))    SBI(k, K_E_REV);
    if (!READ(RF_KEY_E_FWD_PIN))    SBI(k, K_E_FWD);
    if (!READ(RF_KEY_PAUSE_PIN))    SBI(k, K_PAUSE);
    if (!READ(RF_KEY_CONTINUE_PIN)) SBI(k, K_CONT);
    return k;
  }

  // display keys up / down / right: MarlinUI reads them in the interrupt (no tone there), so the key tone
  // comes from here like for OK / back (quick_feedback) and the keys above. Bit 0 up, 1 down, 2 right.
  uint8_t menu_key_state, menu_key_raw_last;
  uint8_t read_menu_keys() {
    uint8_t k = 0;
    #if BUTTON_EXISTS(UP)
      if (!READ(BTN_UP))   SBI(k, 0);
    #endif
    #if BUTTON_EXISTS(DOWN)
      if (!READ(BTN_DOWN)) SBI(k, 1);
    #endif
    #if PIN_EXISTS(RF_KEY_RIGHT)
      if (!READ(RF_KEY_RIGHT_PIN)) SBI(k, 2);
    #endif
    return k;
  }
}

//
// Settings (EEPROM)
//
void Renkforce::reset_settings() {
  constexpr uint16_t cur[] = RF_DRV8711_CURRENT, mst[] = RF_DRV8711_MICROSTEPS;
  static_assert(COUNT(cur) == RF_DRV_COUNT && COUNT(mst) == RF_DRV_COUNT, "RF_DRV8711_CURRENT / _MICROSTEPS need 5 values.");
  for (uint8_t d = 0; d < RF_DRV_COUNT; ++d) {
    settings.drv_current[d] = cur[d];
    settings.drv_microsteps[d] = mst[d];
  }
  settings.probe_trigger   = RF_LOADCELL_TRIGGER;
  settings.pause_min       = RF_EMERGENCY_PAUSE_MIN;
  settings.pause_max       = RF_EMERGENCY_PAUSE_MAX;
  settings.pause_pos[0]    = RF_PAUSE_POS_X;
  settings.pause_pos[1]    = RF_PAUSE_POS_Y;
  settings.pause_pos[2]    = RF_PAUSE_POS_Z;
  settings.sense_auto      = false;
  settings.sense_threshold = RF_SENSE_OFFSET_DIGITS;
  settings.sense_max_um    = RF_SENSE_OFFSET_MAX_UM;
  settings.flow_min        = RF_FLOW_COMP_MIN;
  settings.flow_max        = RF_FLOW_COMP_MAX;
  settings.flow_percent    = -ABS(RF_FLOW_COMP_FLOW_PERCENT);   // only less flow / slower
  settings.feed_percent    = -ABS(RF_FLOW_COMP_FEED_PERCENT);
  settings.case_fan_mode   = 0;
  // RGB light like RF Repetier (RF2000.h RGB_*, Eeprom.cpp default mode automatic)
  constexpr uint8_t rgb_def[RF_RGB_COLORS][3] = {
    { 255,   0,   0 },   // heating
    { 255, 255, 255 },   // printing
    {   0,   0, 255 },   // cooling
    { 255, 255, 255 },   // idle
    { 128, 128, 255 }    // manual
  };
  settings.rgb_mode = RF_RGB_AUTO;
  for (uint8_t c = 0; c < RF_RGB_COLORS; ++c) for (uint8_t i = 0; i < 3; ++i) settings.rgb[c][i] = rgb_def[c][i];
  settings.case_light = ENABLED(CASE_LIGHT_DEFAULT_ON);
  for (uint8_t e = 0; e < EXTRUDERS; ++e) settings.hotend[e] = RF_HOTEND;   // M305/M301 defaults follow RF_HOTEND too
  settings.digit_zcomp = RF_DIGIT_ZCOMP_DEFAULT;
  settings.estop_min   = RF_EMERGENCY_STOP_MIN;
  settings.estop_max   = RF_EMERGENCY_STOP_MAX;
  settings.key_tone    = true;
  settings.melody      = true;
  for (uint8_t e = 0; e < EXTRUDERS; ++e) {
    set_filament(e, e ? float(RF_FILAMENT_DIA_T1) : float(RF_FILAMENT_DIA));
    set_nozzle(e, e ? float(RF_NOZZLE_DIA_T1) : float(RF_NOZZLE_DIA));
  }
  apply_settings();
}

void Renkforce::apply_settings() {
  for (uint8_t d = 0; d < RF_DRV_COUNT; ++d) {
    if (!RF_DRV8711::valid_microsteps(settings.drv_microsteps[d])) settings.drv_microsteps[d] = 32;
    NOMORE(settings.drv_current[d], uint16_t(RF_DRV8711_CURRENT_LIMIT));
  }
  if (settings.probe_trigger < 5) settings.probe_trigger = RF_LOADCELL_TRIGGER;
  if (settings.rgb_mode > RF_RGB_MANUAL) settings.rgb_mode = RF_RGB_AUTO;
  for (uint8_t e = 0; e < EXTRUDERS; ++e) if (!WITHIN(settings.hotend[e], 1, RF_HOTEND_TYPES)) settings.hotend[e] = RF_HOTEND;
  TERN_(CASE_LIGHT_ENABLE, caselight.on = settings.case_light);   // caselight.init() follows in setup
  #if PIN_EXISTS(RF_RGB_R)
    if (ready) rf_rgb.set_mode(settings.rgb_mode);
  #endif
  rf_key_tone = settings.key_tone;
  for (uint8_t e = 0; e < EXTRUDERS; ++e) {
    if (settings.filament[e] >= RF_FILAMENT_COUNT) set_filament(e, e ? float(RF_FILAMENT_DIA_T1) : float(RF_FILAMENT_DIA));
    if (settings.nozzle[e] >= RF_NOZZLE_COUNT)     set_nozzle(e, e ? float(RF_NOZZLE_DIA_T1) : float(RF_NOZZLE_DIA));
  }
  if (ready) clone_check();
  rf_drv.refresh();   // no reset at runtime, the drivers would lose their microstep position
}

//
// Filament and nozzle per extruder (EEPROM). The Configuration.h values RF_FILAMENT_DIA(_T1) / RF_NOZZLE_DIA(_T1)
// are only the defaults of the first start (and of "Werkseinstellungen").
//
static const float rf_fil_choices[RF_FILAMENT_COUNT] = RF_FILAMENT_CHOICES,
                   rf_noz_choices[RF_NOZZLE_COUNT]   = RF_NOZZLE_CHOICES;

static uint8_t nearest_choice(const float *c, const uint8_t n, const float mm, bool &exact) {
  uint8_t best = 0;
  for (uint8_t i = 1; i < n; ++i) if (ABS(c[i] - mm) < ABS(c[best] - mm)) best = i;
  exact = ABS(c[best] - mm) < 0.03f;
  return best;
}

float Renkforce::filament_dia(const uint8_t e) {
  const uint8_t i = settings.filament[e < EXTRUDERS ? e : 0];
  return rf_fil_choices[i < RF_FILAMENT_COUNT ? i : 1];
}
float Renkforce::nozzle_dia(const uint8_t e) {
  const uint8_t i = settings.nozzle[e < EXTRUDERS ? e : 0];
  return rf_noz_choices[i < RF_NOZZLE_COUNT ? i : 2];
}
bool Renkforce::set_filament(const uint8_t e, const float mm) {
  if (e >= EXTRUDERS) return false;
  bool exact; settings.filament[e] = nearest_choice(rf_fil_choices, RF_FILAMENT_COUNT, mm, exact);
  return exact;
}
bool Renkforce::set_nozzle(const uint8_t e, const float mm) {
  if (e >= EXTRUDERS) return false;
  bool exact; settings.nozzle[e] = nearest_choice(rf_noz_choices, RF_NOZZLE_COUNT, mm, exact);
  return exact;
}
bool Renkforce::clone_allowed() {
  #if HAS_MULTI_EXTRUDER
    return settings.filament[0] == settings.filament[1] && settings.nozzle[0] == settings.nozzle[1];
  #else
    return false;
  #endif
}
void Renkforce::clone_check() {
  #if ENABLED(MULTI_NOZZLE_DUPLICATION)
    if (extruder_duplication_enabled && !clone_allowed() && !printingIsActive()) {
      set_duplication_enabled(false);
      SERIAL_ECHOLNPGM("Klon-Druck aus: Filament oder Duese links/rechts verschieden");
      LCD_MESSAGE_F("Klon-Druck aus");
    }
  #endif
}

//
// Melody at the print end (like Klipper RF_MELODY): beginning of "La Cucaracha" (in C: G G G C E, G G G C E,
// C C B B A A G = "la cucaracha, la cucaracha, ya no puede caminar"), not the whole song.
// SD prints: M1001, host prints: M3925 from the end G-code of the Config Creator. Played at most once
// per minute (SD file with M3925 and M1001). The tone queue waits when it is full.
//
void Renkforce::play_melody(const bool force) {
  static millis_t last_ms;
  if (!force && (!settings.melody || (last_ms && PENDING(millis(), last_ms + 60000UL)))) return;
  last_ms = millis() | 1;
  #if HAS_SOUND
    #define _G6 1568
    #define _A6 1760
    #define _B6 1976
    #define _C7 2093
    #define _E7 2637
    static const uint16_t cucaracha[][2] PROGMEM = {   // ms, Hz (0 = rest)
      { 110, _G6 }, { 40, 0 }, { 110, _G6 }, { 40, 0 }, { 110, _G6 }, { 40, 0 }, { 420, _C7 }, { 60, 0 }, { 560, _E7 }, { 220, 0 },
      { 110, _G6 }, { 40, 0 }, { 110, _G6 }, { 40, 0 }, { 110, _G6 }, { 40, 0 }, { 420, _C7 }, { 60, 0 }, { 560, _E7 }, { 320, 0 },
      { 260, _C7 }, { 40, 0 }, { 130, _C7 }, { 30, 0 }, { 130, _B6 }, { 30, 0 }, { 130, _B6 }, { 30, 0 },
      { 130, _A6 }, { 30, 0 }, { 130, _A6 }, { 30, 0 }, { 600, _G6 }
    };
    for (uint8_t i = 0; i < COUNT(cucaracha); ++i)
      BUZZ(pgm_read_word(&cucaracha[i][0]), pgm_read_word(&cucaracha[i][1]));
    #undef _G6
    #undef _A6
    #undef _B6
    #undef _C7
    #undef _E7
  #endif
}

//
// Hotend type (RF Repetier menu "Sens.", EXT0_HOTEND_TYPE): thermistor (custom 1000, M305) and PID (M301)
//   Thermistor values: Steinhart-Hart fits to the Repetier tables with 4.7k pull-up, max. 1.1 C off at 150..280 C.
//
static const rf_hotend_t rf_hotends[RF_HOTEND_TYPES] = {
  { 96457.6f, 4804.12f, 1.2998e-7f, 37.52f, 10.00f, 35.18f },   // V1:  Repetier sensor 3, PID HT2
  { 96457.6f, 4804.12f, 1.2998e-7f, 12.50f,  3.20f, 18.00f },   // V2:  Repetier sensor 3, PID HT3 (stock)
  { 97605.0f, 4643.66f, 1.0327e-7f, 17.11f,  2.05f, 35.75f },   // V3:  Repetier sensor 13 (NTC 3950), PID HT4
  { 98236.1f, 4734.76f, 7.5708e-8f, 12.50f,  3.20f, 18.00f }    // E3D: Repetier sensor 8 (Semitec 104GT-2), PID start HT3
};

FSTR_P Renkforce::hotend_name(const uint8_t type) {
  switch (type) {
    case RF_HOTEND_V1:  return F("V1");
    case RF_HOTEND_V2:  return F("V2 Original");
    case RF_HOTEND_V3:  return F("V3 NTC3950");
    case RF_HOTEND_E3D: return F("E3D 104GT2");
    default:            return F("?");
  }
}

void Renkforce::set_hotend(const uint8_t e, const uint8_t type, const bool apply) {
  if (e >= EXTRUDERS || !WITHIN(type, 1, RF_HOTEND_TYPES)) return;
  settings.hotend[e] = type;
  if (!apply) return;
  const rf_hotend_t &h = rf_hotends[type - 1];
  const uint8_t ti = e;   // CTI_HOTEND_0 / CTI_HOTEND_1 come first in the custom thermistor list
  thermalManager.set_pull_up_res(ti, 4700);
  thermalManager.set_res25(ti, h.r25);
  thermalManager.set_beta(ti, h.beta);
  thermalManager.set_sh_coeff(ti, h.shc);
  thermalManager.setPID(e, h.kp, h.ki, h.kd);   // shared by both hotends (no PID_PARAMS_PER_HOTEND)
}

void Renkforce::before_save() {
  TERN_(CASE_LIGHT_ENABLE, settings.case_light = caselight.on);
}

void Renkforce::report_settings(const bool forReplay) {
  #define _RF_ECHO_CMD(S) do{ if (!forReplay) SERIAL_ECHO_START(); SERIAL_ECHOPGM(S); }while(0)
  if (!forReplay) { SERIAL_ECHO_MSG("; Renkforce DRV8711 current (mA), microsteps:"); }
  _RF_ECHO_CMD("  M906");
  SERIAL_ECHOLNPGM(" X", settings.drv_current[RF_DRV_X], " Y", settings.drv_current[RF_DRV_Y],
                   " Z", settings.drv_current[RF_DRV_Z], " T0 E", settings.drv_current[RF_DRV_E0]);
  #if HAS_MULTI_EXTRUDER
    _RF_ECHO_CMD("  M906");
    SERIAL_ECHOLNPGM(" T1 E", settings.drv_current[RF_DRV_E1]);
  #endif
  _RF_ECHO_CMD("  M350");
  SERIAL_ECHOLNPGM(" X", settings.drv_microsteps[RF_DRV_X], " Y", settings.drv_microsteps[RF_DRV_Y],
                   " Z", settings.drv_microsteps[RF_DRV_Z], " E", settings.drv_microsteps[RF_DRV_E0]);
  if (!forReplay) { SERIAL_ECHO_MSG("; Renkforce load cell: probe delta, emergency pause, sense offset, flow compensation:"); }
  _RF_ECHO_CMD("  M3050");
  SERIAL_ECHOLNPGM(" S", settings.probe_trigger);
  _RF_ECHO_CMD("  M3075");
  SERIAL_ECHOLNPGM(" L", settings.pause_min, " H", settings.pause_max);
  _RF_ECHO_CMD("  M3105");
  SERIAL_ECHOLNPGM(" X", settings.pause_pos[0], " Y", settings.pause_pos[1], " Z", settings.pause_pos[2]);
  if (!forReplay) { SERIAL_ECHO_MSG("; Renkforce hotend type (1 V1, 2 V2, 3 V3, 4 E3D), A0 = only store:"); }
  for (uint8_t e = 0; e < EXTRUDERS; ++e) {
    _RF_ECHO_CMD("  M3930");
    SERIAL_ECHOLNPGM(" T", e, " S", settings.hotend[e], " A0");
  }
  _RF_ECHO_CMD("  M3909");
  SERIAL_ECHOLNPGM(" P", settings.sense_threshold, " S", settings.sense_max_um, " A", settings.sense_auto, " D1");
  _RF_ECHO_CMD("  M3911");
  SERIAL_ECHOLNPGM(" S", settings.flow_percent, " F", settings.feed_percent, " L", settings.flow_min, " H", settings.flow_max);
  _RF_ECHO_CMD("  M3920");
  SERIAL_ECHOLNPGM(" S", settings.digit_zcomp);
  _RF_ECHO_CMD("  M3076");
  SERIAL_ECHOLNPGM(" S", settings.estop_min, " P", settings.estop_max);
  _RF_ECHO_CMD("  M3924");
  SERIAL_ECHOLNPGM(" K", settings.key_tone, " M", settings.melody);
  if (!forReplay) { SERIAL_ECHO_MSG("; Renkforce filament / nozzle (mm) per extruder:"); }
  for (uint8_t e = 0; e < EXTRUDERS; ++e) {
    _RF_ECHO_CMD("  M3931");
    SERIAL_ECHOLNPGM(" T", e, " F", filament_dia(e), " D", nozzle_dia(e));
  }
  #if PIN_EXISTS(RF_RGB_R)
    if (!forReplay) { SERIAL_ECHO_MSG("; Renkforce RGB light: mode, colors heating/printing/cooling/idle/manual:"); }
    _RF_ECHO_CMD("  M3308");
    SERIAL_ECHOLNPGM(" P", settings.rgb_mode);
    for (uint8_t c = 0; c < RF_RGB_COLORS; ++c) {
      _RF_ECHO_CMD("  M");
      SERIAL_ECHO(int(3303 + c));
      SERIAL_ECHOLNPGM(" R", settings.rgb[c][0], " U", settings.rgb[c][1], " B", settings.rgb[c][2]);
    }
  #endif
}

//
// Setup
//
void Renkforce::init() {
  rf_drv.init();
  #if ENABLED(MULTI_NOZZLE_DUPLICATION)
    duplication_e_mask = 0x03;   // Klon-Druck: T0 + T1, damit M605 S2 ohne P/E reicht
  #endif
  rf_loadcell.init();
  TERN_(AUTO_BED_LEVELING_BILINEAR, rf_zmatrix.init());   // active heat bed matrix from the 24C256

  SET_INPUT_PULLUP(RF_KEY_Z_UP_PIN);
  SET_INPUT_PULLUP(RF_KEY_Z_DOWN_PIN);
  SET_INPUT_PULLUP(RF_KEY_E_REV_PIN);
  SET_INPUT_PULLUP(RF_KEY_E_FWD_PIN);
  SET_INPUT_PULLUP(RF_KEY_PAUSE_PIN);
  SET_INPUT_PULLUP(RF_KEY_CONTINUE_PIN);

  #if PIN_EXISTS(RF_CASE_FAN)
    OUT_WRITE(RF_CASE_FAN_PIN, LOW);
  #endif
  #if PIN_EXISTS(RF_OUTPUT_230V)
    OUT_WRITE(RF_OUTPUT_230V_PIN, LOW);
  #endif
  #if PIN_EXISTS(RF_FET1)
    OUT_WRITE(RF_FET1_PIN, LOW);
    OUT_WRITE(RF_FET2_PIN, LOW);
  #endif

  ready = true;
  #if PIN_EXISTS(RF_RGB_R)
    rf_rgb.init();   // starts dark and fades into the color of the stored mode
  #endif
}

void Renkforce::on_homing() {
  // Homing ends the sense offset of the last print (as in Klipper z_sense_offset)
  sense_enabled = false;
  sense_offset = 0;
  sense_steps = 0;
}

//
// Called from idle()
//
#if ENABLED(RF_ZCOMP_STEPPER)

  int32_t Renkforce::zcomp_applied = 0;

  // Like RF Repetier recalculateHeatBedZCompensation(): the moves stay as they are, Z follows the matrix height at
  // the position the steppers really are (not the queue), faded out up to the fade height (M420 Z, default 10 mm).
  void Renkforce::zcomp_update() {
    if (!all_axes_trusted()) { zcomp_applied = 0; return; }   // position lost (G28, motors off): nothing to take back
    int32_t target = 0;
    if (planner.leveling_active && bedlevel.has_mesh()) {
      const xyz_pos_t p = { planner.get_axis_position_mm(X_AXIS), planner.get_axis_position_mm(Y_AXIS), planner.get_axis_position_mm(Z_AXIS) };
      const float f = planner.fade_scaling_factor_for_z(p.z);
      if (f) target = LROUND(f * bedlevel.get_z_correction(p) * planner.settings.axis_steps_per_mm[Z_AXIS]);
      // RF Repetier FEATURE_DIGIT_Z_COMPENSATION: the load cell bends under the force, the bed gives way (Z +)
      if (settings.digit_zcomp && printing_now() && rf_loadcell.ok)
        target += LROUND(_MIN(digit_zcomp_digits * (1.0f / (RF_DIGIT_ZCOMP_DIV)), float(RF_DIGIT_ZCOMP_MAX_MM))
                         * planner.settings.axis_steps_per_mm[Z_AXIS]);
    }
    const int32_t d = constrain(target - zcomp_applied, -15000L, 15000L);
    if (!d) return;
    CRITICAL_SECTION_START();
    babystep.steps[BS_AXIS_IND(Z_AXIS)] += int16_t(d);          // + = nozzle away from the bed, like the planner correction
    CRITICAL_SECTION_END();
    zcomp_applied += d;
  }

  void Renkforce::zcomp_sync() {
    zcomp_update();
    const millis_t timeout = millis() + 20000UL;
    while (babystep.steps[BS_AXIS_IND(Z_AXIS)] && PENDING(millis(), timeout)) idle();
  }

#endif

void Renkforce::idle() {
  if (!ready) return;   // idle() also runs during setup, before Wire and the pins are set up
  const millis_t ms = millis();

  #if ENABLED(RF_ZCOMP_STEPPER)
    static millis_t zcomp_next_ms;
    if (ELAPSED(ms, zcomp_next_ms)) { zcomp_next_ms = ms + 2; zcomp_update(); }
  #endif

  if (rf_loadcell.update()) handle_sample();

  // print start / end
  const bool printing = printingIsActive();
  if (printing != was_printing) {
    was_printing = printing;
    if (printing) {
      // RF Repetier FEATURE_ZERO_DIGITS: zero the load cell at the start of a print
      if (rf_loadcell.ok && ABS(rf_loadcell.raw) < RF_LOADCELL_IDLE_MAX) rf_loadcell.tare_offset = rf_loadcell.raw;
      ep_count = ep_index = 0;
      flow_count = flow_index = 0;
      key_babystep_mm = 0;
      // RF Repetier: sense offset "AutoStart"
      if (settings.sense_auto && settings.sense_threshold > 0) sense_enable(sense_threshold_now(), settings.sense_max_um, false);
    }
    else {
      // print finished or aborted: switch the compensations off
      sense_enabled = false;
      dyn_flow = dyn_feed = 1.0f;
      if (planner.flow_percentage[active_extruder] == flow_set_pct) {
        planner.set_flow(active_extruder, user_flow_pct);
      }
      if (feedrate_percentage == feed_set_pct) feedrate_percentage = user_feed_pct;
      flow_set_pct = user_flow_pct = planner.flow_percentage[active_extruder];
      feed_set_pct = user_feed_pct = feedrate_percentage;
      // Z adjusted with the keys during the print: ask whether to keep it as the new Z offset
      if (ABS(key_babystep_mm) > 0.0005f) ask_zoffset_save(key_babystep_mm);
      key_babystep_mm = 0;
    }
  }

  if (ELAPSED(ms, key_next_ms)) {
    key_next_ms = ms + 10;
    handle_keys(ms);
  }

  handle_flow(ms);
  handle_case_fan(ms);
  handle_drv_fault(ms);
  #if PIN_EXISTS(RF_RGB_R)
    #if ALL(HAS_MARLINUI_MENU, HAS_MARLINUI_HD44780) && PIN_EXISTS(BTN_BACK)
      // RF Repetier backAction: the back key on the status screen toggles the white light.
      // Only when the status screen was already shown before the key went down (not the key that left a menu).
      static millis_t status_since_ms;
      static bool back_last;
      if (!ui.on_status_screen()) status_since_ms = 0;
      else if (!status_since_ms) status_since_ms = ms ? ms : 1;
      const bool back = !READ(BTN_BACK);
      if (back != back_last) {
        back_last = back;
        if (back && status_since_ms && ms - status_since_ms > 300) rf_rgb.toggle_white();
        status_since_ms = status_since_ms ? ms : 0;   // debounce: next toggle earliest 300 ms later
      }
    #endif
    rf_rgb.idle(ms);
  #endif
}

void Renkforce::handle_sample() {
  if (estop_active) return;   // emergency stop runs (planner.synchronize() calls idle())
  const int16_t v = rf_loadcell.value();
  estop_sample(v);
  digit_sample(v);
  emergency_sample(v);
  if (sense_enabled) sense_sample(v);
  flow_buf[flow_index] = v;
  flow_index = (flow_index + 1) % COUNT(flow_buf);
  if (flow_count < COUNT(flow_buf)) ++flow_count;
}

//
// Emergency pause (RF Repetier FEATURE_EMERGENCY_PAUSE, M3075)
//
void Renkforce::emergency_sample(const int16_t v) {
  // a requested pause is done once the print runs again (resumed by key, display or host)
  if (ep_pending && printing_now() && ELAPSED(millis(), ep_pending_ms + 10000UL)) ep_pending = false;
  if ((!settings.pause_min && !settings.pause_max) || ep_pending || !printing_now() || !all_homed_xyz()) { ep_count = 0; return; }
  ep_buf[ep_index] = v;
  ep_index = (ep_index + 1) % (RF_EMERGENCY_PAUSE_SAMPLES);
  if (ep_count < RF_EMERGENCY_PAUSE_SAMPLES) { ++ep_count; return; }
  int32_t sum = 0;
  for (uint8_t i = 0; i < RF_EMERGENCY_PAUSE_SAMPLES; ++i) sum += ep_buf[i];
  const int16_t avg = int16_t(sum / (RF_EMERGENCY_PAUSE_SAMPLES));
  if ((settings.pause_min && avg < settings.pause_min) || (settings.pause_max && avg > settings.pause_max)) {
    ep_count = 0;
    SERIAL_ECHOLNPGM("RF: Notfall-Pause, DMS ", avg, " ausserhalb ", settings.pause_min, "..", settings.pause_max);
    pause_print(true);
  }
}

//
// Digit Z compensation (RF Repetier FEATURE_DIGIT_Z_COMPENSATION): running average of the force like Repetier
// (sum of 4 samples, 3/4 of it kept). zcomp_update() turns it into Z steps.
//
void Renkforce::digit_sample(const int16_t v) {
  if (!printing_now()) { dz_sum = 0; dz_n = 0; digit_zcomp_digits = 0; return; }
  dz_sum += v;
  if (++dz_n < 4) return;
  const int16_t avg = int16_t(dz_sum / 4);
  dz_sum = int32_t(avg) * 3;
  dz_n = 3;
  digit_zcomp_digits = ABS(avg);   // Repetier: always positive (a load cell mounted the other way round)
}

//
// Emergency stop Z/E (RF Repetier FEATURE_EMERGENCY_STOP_Z_AND_E, M3076). Average of 2 samples (~125 ms):
//  - outside the limits: the stepper ISR skips extruder steps (rf_e_skip), the filament is not pushed further
//  - and Z is moving: stop at once, bed 5 mm down, everything off (Repetier doEmergencyStop, reset needed)
//
void Renkforce::estop_sample(const int16_t v) {
  const int16_t avg = int16_t((int32_t(v) + estop_last) / 2);
  estop_last = v;
  if ((!settings.estop_min && !settings.estop_max) || !rf_loadcell.ok) { rf_e_skip = false; return; }
  const bool out = (settings.estop_min && avg < settings.estop_min) || (settings.estop_max && avg > settings.estop_max);
  if (out != rf_e_skip) {
    rf_e_skip = out;
    if (out) SERIAL_ECHOLNPGM("RF Not-Stopp: DMS ", avg, " ausserhalb ", settings.estop_min, "..", settings.estop_max, ", Extruder steht");
    else     SERIAL_ECHOLNPGM("RF Not-Stopp: DMS wieder im Bereich, Extruder laeuft");
  }
  if (!out || !stepper.axis_is_moving(Z_AXIS)) return;

  estop_active = true;
  rf_e_skip = false;
  SERIAL_ERROR_MSG("Not-Stopp Z: DMS ", avg, " bei Z-Fahrt, Bett 5 mm runter, alles aus");
  planner.quick_stop();
  set_current_from_steppers_for_axis(ALL_AXES_ENUM);
  sync_plan_position();
  current_position.z += 5.0f;   // like Repetier moveAxis(+5 mm), also without homing
  if (axis_is_trusted(Z_AXIS)) NOMORE(current_position.z, float(Z_MAX_POS));
  planner.buffer_line(current_position, homing_feedrate(Z_AXIS));
  planner.synchronize();
  kill(F("Not-Stopp Z (DMS)"));
}

void Renkforce::pause_print(const bool emergency) {
  if (!printingIsActive() || printingIsPaused() || TERN0(ADVANCED_PAUSE_FEATURE, did_pause_print)) return;
  if (emergency) LCD_ALERTMESSAGE_F("Notfall-Pause (DMS)");
  ep_pending = true;
  ep_pending_ms = millis();
  #if ENABLED(PARK_HEAD_ON_PAUSE)
    // park at the RF pause position (RF Repetier M3105), works for SD and host prints
    static char cmd[40];
    sprintf_P(cmd, PSTR("M125 X%i Y%i Z%i"), settings.pause_pos[0], settings.pause_pos[1], settings.pause_pos[2]);
    queue.inject(cmd);
  #elif HAS_MEDIA
    queue.inject(F("M25"));
  #elif ENABLED(HOST_ACTION_COMMANDS)
    hostui.pause();
  #endif
}

void Renkforce::continue_print() {
  ep_pending = false;
  #if HAS_RESUME_CONTINUE
    if (wait_for_user) { wait_for_user = false; return; }   // same as a click on the display
  #endif
  #if HAS_MEDIA
    if (card.isPaused()) { queue.inject(F("M24")); return; }
  #endif
  #if ENABLED(HOST_ACTION_COMMANDS)
    if (printingIsPaused()) hostui.resume();
  #endif
}

//
// Sense offset (RF Repetier FEATURE_SENSIBLE_PRESSURE, Klipper z_sense_offset)
// While Z <= RF_SENSE_OFFSET_MAX_Z: when the averaged force is over the threshold the
// nozzle is lifted in small steps, at most sense_max_um. The offset stays for the print.
//
// Klon-Druck: zwei Duesen druecken auf das Bett, die Kraft ist hoeher -> eigene Schwelle je Filament
int16_t Renkforce::sense_threshold_now() {
  #if ENABLED(MULTI_NOZZLE_DUPLICATION)
    if (extruder_duplication_enabled && settings.sense_threshold > 0)
      return filament_dia(0) < 2.0f ? RF_SENSE_OFFSET_CLONE_175 : RF_SENSE_OFFSET_CLONE_285;
  #endif
  return settings.sense_threshold;
}

// store = false: only for this print (clone threshold), the setting stays
void Renkforce::sense_enable(const int16_t threshold, const uint16_t max_um, const bool store/*=true*/) {
  if (store) settings.sense_threshold = threshold;
  sense_thr = threshold;
  sense_thr_auto = !store;
  settings.sense_max_um = max_um;
  sense_enabled = threshold > 0 && max_um > 0;
  sense_sum = sense_n = sense_last = sense_reported = 0;
  sense_samples = sense_over = 0;
  sense_force_max = 0;
  sense_done = sense_max_reported = false;
}

void Renkforce::sense_disable() { sense_enabled = false; }

// M605 S2 im Start-G-Code kommt nach dem AutoStart: laufende Schwelle nachziehen
void Renkforce::sense_clone_changed() {
  if (sense_enabled && sense_thr_auto) {
    sense_thr = sense_threshold_now();
    SERIAL_ECHOLNPGM("Sense Offset: Schwelle ", sense_thr);
  }
}

void Renkforce::sense_sample(const int16_t v) {
  if (!printing_now()) return;
  const float max_off = settings.sense_max_um * 0.001f;
  if (current_position.z > RF_SENSE_OFFSET_MAX_Z) {
    if (sense_samples && !sense_done) {
      sense_done = true;
      SERIAL_ECHOLNPGM("RF Sense Offset erster Layer: ", int16_t(sense_offset * 1000), " um, Kraft max ", sense_force_max,
                       ", ueber Schwelle ", sense_over, " von ", sense_samples);
    }
    return;
  }

  constexpr uint8_t n_avg = 10;          // Klipper n_average_force
  constexpr float smoothing = 0.5f, rel_tol = 0.1f, acuteness = 24.0f, max_steps = 48.0f, step_mm = 0.001f;
  sense_sum += v;
  sense_n += 1;
  if (sense_n < n_avg) return;
  const float f = ABS(sense_sum) / n_avg;
  sense_sum *= smoothing;
  sense_n *= smoothing;

  ++sense_samples;
  NOLESS(sense_force_max, int16_t(f));
  const float thr = sense_thr;
  if (f < thr) { sense_last = f; return; }
  ++sense_over;

  const bool exceed = f > thr * (1 + rel_tol);
  float n_steps = 1;
  if (exceed && f >= sense_last) {
    n_steps += _MIN((f / thr - 1) * acuteness, max_steps);
    n_steps -= (n_steps - 1) * (sense_offset / max_off);
  }
  if (!exceed && f < sense_last) n_steps = 0;
  sense_last = f;

  sense_offset = _MIN(sense_offset + n_steps * step_mm, max_off);

  #if ENABLED(BABYSTEPPING)
    const int32_t target = LROUND(sense_offset * planner.settings.axis_steps_per_mm[Z_AXIS]);
    if (target != sense_steps) {
      babystep.add_steps(Z_AXIS, int16_t(target - sense_steps));   // + = nozzle away from the bed
      sense_steps = target;
    }
  #endif

  if (sense_offset >= max_off && !sense_max_reported) {
    sense_max_reported = true;
    SERIAL_ECHOLNPGM("RF Sense Offset: Obergrenze ", int16_t(sense_offset * 1000), " um erreicht");
  }
  else if (sense_offset >= sense_reported + 0.02f) {
    sense_reported = sense_offset;
    SERIAL_ECHOLNPGM("RF Sense Offset: ", int16_t(sense_offset * 1000), " um (Kraft ", int16_t(f), ")");
  }
}

//
// Digit flow compensation (RF Repetier FEATURE_DIGIT_FLOW_COMPENSATION, Klipper rf1000_pressure_guard)
// Between flow_min and flow_max digits the flow / speed change linearly up to flow_percent / feed_percent.
//
void Renkforce::handle_flow(const millis_t ms) {
  if (PENDING(ms, flow_next_ms)) return;
  flow_next_ms = ms + 250;

  const uint8_t e = active_extruder;
  // keep changes made by the user (M220 / M221 / display)
  if (planner.flow_percentage[e] != flow_set_pct)
    user_flow_pct = dyn_flow > 0.01f ? int16_t(planner.flow_percentage[e] / dyn_flow + 0.5f) : planner.flow_percentage[e];
  if (feedrate_percentage != feed_set_pct)
    user_feed_pct = dyn_feed > 0.01f ? int16_t(feedrate_percentage / dyn_feed + 0.5f) : feedrate_percentage;

  float goal_flow = 1.0f, goal_feed = 1.0f;
  // Klon-Druck: zwei Duesen druecken, die Kraft ist etwa doppelt so hoch -> Kompensation aus
  const bool clone = TERN0(MULTI_NOZZLE_DUPLICATION, extruder_duplication_enabled);
  const bool on = (settings.flow_percent || settings.feed_percent) && settings.flow_max > settings.flow_min && !clone;
  if (on && flow_count && printing_now() && current_position.z > RF_FLOW_COMP_MIN_Z) {
    int32_t sum = 0;
    for (uint8_t i = 0; i < flow_count; ++i) sum += flow_buf[i];
    const float d = ABS(float(sum) / flow_count);
    const float share = d <= settings.flow_min ? 0.0f : d >= settings.flow_max ? 1.0f
                      : (d - settings.flow_min) / float(settings.flow_max - settings.flow_min);
    // only less flow / slower, also if a positive value got into the settings
    goal_flow = 1.0f - 0.01f * ABS(settings.flow_percent) * share;
    goal_feed = 1.0f - 0.01f * ABS(settings.feed_percent) * share;
  }

  // flow follows at once, the speed is ramped by 1 % per update (as in the firmware)
  dyn_flow = goal_flow;
  if (ABS(goal_feed - dyn_feed) <= 0.01f) dyn_feed = goal_feed;
  else dyn_feed += goal_feed > dyn_feed ? 0.01f : -0.01f;

  const int16_t new_flow = int16_t(user_flow_pct * dyn_flow + 0.5f),
                new_feed = int16_t(user_feed_pct * dyn_feed + 0.5f);
  if (new_flow != planner.flow_percentage[e]) planner.set_flow(e, new_flow);
  if (new_feed != feedrate_percentage) feedrate_percentage = new_feed;
  flow_set_pct = new_flow;
  feed_set_pct = new_feed;
}

/**
 * DRV8711 fault watch. On overcurrent, overtemperature or gate driver fault the DRV8711 switches
 * its bridge off: the axis stops while the print would go on. Once per second the STATUS register
 * of each enabled driver is read (only if CTRL reads back as written, otherwise the answer is not
 * trusted). A sleeping driver (motor off) sets UVLO again and again and also pulls the shared FAULTn
 * low, so FAULTn alone is no trigger, and UVLO only counts after 10 s in a row.
 * On a fault: report (M122), pause the print, clear the flags (at most every 10 s) and write mode +
 * current again, so the bridge works for parking. Klipper drv8711.py does the same checks.
 */
static bool rf_drv_enabled(const uint8_t d) {
  switch (d) {
    case RF_DRV_X:  return stepper.axis_is_enabled(X_AXIS);
    case RF_DRV_Y:  return stepper.axis_is_enabled(Y_AXIS);
    case RF_DRV_Z:  return stepper.axis_is_enabled(Z_AXIS);
    case RF_DRV_E0: return stepper.axis_is_enabled(E_AXIS E_OPTARG(0));
    #if HAS_MULTI_EXTRUDER
      case RF_DRV_E1: return stepper.axis_is_enabled(E_AXIS E_OPTARG(1));
    #endif
    default: break;
  }
  return false;
}

void Renkforce::handle_drv_fault(const millis_t ms) {
  static millis_t next_ms, cleared_ms;
  static uint8_t on_count[RF_DRV_COUNT], uvlo_count[RF_DRV_COUNT];
  static bool reported;
  if (!rf_drv.initialized || PENDING(ms, next_ms)) return;
  next_ms = ms + 1000;

  uint8_t bad = 0;   // bit per driver
  for (uint8_t d = 0; d < RF_DRV_COUNT; ++d) {
    if (!rf_drv_enabled(d)) { on_count[d] = uvlo_count[d] = 0; continue; }
    if (on_count[d] < 2) { ++on_count[d]; continue; }   // first check 1..2 s after the motor came on
    if (!rf_drv.ctrl_ok(d)) continue;
    const uint16_t st = rf_drv.read_status(d) & 0x3F;   // OTS, AOCP, BOCP, APDF, BPDF, UVLO
    if (!st) { uvlo_count[d] = 0; continue; }
    if (st == 0x20 && uvlo_count[d] < 10) { ++uvlo_count[d]; rf_drv.clear_status(d); continue; }
    SBI(bad, d);
  }
  if (!bad) { reported = false; return; }
  if (reported) return;
  reported = true;

  static char msg[32];
  strcpy_P(msg, PSTR("Treiberfehler"));
  for (uint8_t d = 0; d < RF_DRV_COUNT; ++d) if (TEST(bad, d)) {
    rf_drv.report_status(d);
    strcat_P(msg, PSTR(" "));
    strcat_P(msg, rf_drv.name(d));
  }
  SERIAL_ERROR_MSG("RF: DRV8711 hat abgeschaltet (M122)");
  ui.set_status(msg, true);
  pause_print(false);
  // Clear at most every 10 s, so a driver with a lasting short is not switched on again and again
  if (!cleared_ms || ELAPSED(ms, cleared_ms + 10000UL)) {
    cleared_ms = ms ? ms : 1;
    for (uint8_t d = 0; d < RF_DRV_COUNT; ++d) if (TEST(bad, d)) rf_drv.clear_status(d);
    rf_drv.refresh();
  }
}

//
// Case fan (RF Repetier FEATURE_CASE_FAN): on while motors or heaters are on, off 60 s later
//
void Renkforce::set_case_fan_mode(const uint8_t m) { settings.case_fan_mode = _MIN(m, 2); }

void Renkforce::handle_case_fan(const millis_t ms) {
  #if PIN_EXISTS(RF_CASE_FAN)
    bool want;
    switch (settings.case_fan_mode) {
      case 1: want = true; break;
      case 2: want = false; break;
      default: {
        bool active = stepper.axis_enabled.bits || printingIsActive() || thermalManager.degTargetBed() > 0;
        HOTEND_LOOP() if (thermalManager.degTargetHotend(e) > 0) active = true;
        if (active) fan_off_ms = ms + SEC_TO_MS(RF_CASE_FAN_OFF_DELAY);
        want = active || PENDING(ms, fan_off_ms);
      }
    }
    if (want != fan_on) { fan_on = want; WRITE(RF_CASE_FAN_PIN, want); }
  #else
    UNUSED(ms);
  #endif
}

void Renkforce::set_output(const uint8_t which, const bool on) {
  switch (which) {
    #if PIN_EXISTS(RF_OUTPUT_230V)
      case 0: WRITE(RF_OUTPUT_230V_PIN, on); break;
    #endif
    #if PIN_EXISTS(RF_FET1)
      case 1: WRITE(RF_FET1_PIN, on); break;
      case 2: WRITE(RF_FET2_PIN, on); break;
      case 3: set_case_fan_mode(on ? 1 : 2); break;   // FET3 = case fan
    #endif
    default: UNUSED(on); break;
  }
}

//
// Microsteps: the axis keeps its position in mm, steps/mm are rescaled
//
void Renkforce::change_microsteps(const uint8_t d, const uint16_t ms) {
  if (!RF_DRV8711::valid_microsteps(ms) || ms == settings.drv_microsteps[d]) return;
  const float f = float(ms) / settings.drv_microsteps[d];
  planner.synchronize();
  if (d <= RF_DRV_Z)
    planner.settings.axis_steps_per_mm[d] *= f;
  else {
    #if ENABLED(DISTINCT_E_FACTORS)
      planner.settings.axis_steps_per_mm[E_AXIS + d - RF_DRV_E0] *= f;
    #else
      // both extruders share one steps/mm value: always change both drivers
      planner.settings.axis_steps_per_mm[E_AXIS] *= f;
      rf_drv.set_microsteps(d == RF_DRV_E0 ? RF_DRV_E1 : RF_DRV_E0, ms);
    #endif
  }
  rf_drv.set_microsteps(d, ms);
  planner.refresh_positioning();
}

//
// Z max switch at the lower end of the table (RF2000 / RF2000 v2)
//
#if USE_Z_MAX

  bool Renkforce::z_max_hit() { return READ(Z_MAX_PIN) != Z_MAX_ENDSTOP_INVERTING; }

  // Does a move to this Z have to be watched? Z only grows when the bed moves down.
  bool Renkforce::z_down_needs_guard(const_float_t z, const bool xy_move) {
    const float dist = z - current_position.z;
    if (dist <= 0.000001f) return false;
    if (z_max_hit()) return true;
    if (!axis_is_trusted(Z_AXIS)) return true;        // e.g. the Z raise of G28
    if (z <= RF_Z_MAX_GUARD_HEIGHT) return false;
    // Small steps with XY (leveling) or while printing (layer change) stay normal moves
    return !(dist <= 1.0f && (xy_move || printingIsActive()));
  }

  // Z only move down with the endstops on. Stops at the switch and takes over the position.
  bool Renkforce::z_down_guarded(const_float_t z, const_feedRate_t fr_mm_s) {
    planner.synchronize();
    if (z <= current_position.z) return z_max_hit();
    bool hit = z_max_hit();
    if (!hit) {
      const bool was_enabled = endstops.is_enabled();
      endstops.hit_on_purpose();
      endstops.enable(true);
      current_position.z = z;
      line_to_current_position(fr_mm_s);
      planner.synchronize();
      hit = endstops.trigger_state() != 0;
      if (hit) {
        endstops.hit_on_purpose();
        set_current_from_steppers_for_axis(Z_AXIS);
        sync_plan_position();
      }
      endstops.enable(was_enabled);
    }
    if (hit) SERIAL_ECHOLNPGM("Z max switch reached at Z", current_position.z);
    return hit;
  }

#endif // USE_Z_MAX

//
// Keys next to the display
//
//
// Z key held (RF Repetier MOVE_MODE_SINGLE_MOVE): one long move, stopped when the key is released
//
void Renkforce::z_drive_start(const int8_t dir) {
  #if ENABLED(HOST_KEEPALIVE_FEATURE)
    if (gcode.busy_state != GcodeSuite::NOT_BUSY && gcode.busy_state != GcodeSuite::PAUSED_FOR_USER) return;
  #endif
  if (planner.has_blocks_queued()) return;
  #if USE_Z_MAX
    if (dir > 0 && z_max_hit()) { LCD_MESSAGE_F("Z unten am Schalter"); return; }
  #endif
  float target;
  if (axis_is_trusted(Z_AXIS)) {
    if (dir < 0) {
      // up to Z 0 (switch), never below it (the menu "Hotends ausrichten" may go below with rf.jog)
      if (current_position.z <= 0.0005f) { LCD_MESSAGE_F("Z oben am Schalter"); return; }
      target = 0.0f;
    }
    else
      target = float(Z_MAX_POS);
    z_endstops = false;
  }
  else {
    // not homed: drive until the key is released; upwards the Z switch stops the bed
    target = current_position.z + dir * float(Z_MAX_POS);
    z_endstops = dir < 0;
    if (z_endstops) endstops.enable(true);
  }
  #if USE_Z_MAX
    // bed down: the Z max switch stops the move (z_drive_stop takes over the position)
    if (dir > 0 && !z_endstops) { z_endstops = true; endstops.enable(true); }
  #endif
  if (ABS(target - current_position.z) < 0.0005f) return;
  current_position.z = target;
  line_to_current_position(homing_feedrate(Z_AXIS));
  // like RF Repetier (direct move): start at once. Marlin otherwise holds the first block of an empty
  // queue for BLOCK_DELAY_FOR_1ST_MOVE (100 ms), a short tap was released before the bed moved at all.
  planner.delay_before_delivering = 0;
  z_driving = jogging = true;
}

void Renkforce::z_drive_stop() {
  planner.quick_stop();
  // quick_stop() blocks new moves for 1 s (meant for aborts) and synchronize() would wait that long.
  // Clear it before waiting: the next tap must work at once.
  planner.cleaning_buffer_counter = 0;
  delay(5);                                    // let the stepper ISR drop the running block (abort flag)
  planner.synchronize();
  set_current_from_steppers_for_axis(ALL_AXES_ENUM);
  sync_plan_position();
  if (z_endstops) { endstops.hit_on_purpose(); endstops.not_homing(); z_endstops = false; }
  z_driving = jogging = false;
}

// Z offset from the print (keys): new home offset like the mod page (Z_DOWN = nozzle away = home offset smaller)
void Renkforce::zoffset_apply(const float mm) {
  #if HAS_M206_COMMAND
    float zo = -home_offset.z * 1000.0f + mm * 1000.0f;
    LIMIT(zo, -10000.0f, 10000.0f);
    set_home_offset(Z_AXIS, -zo / 1000.0f);
    ::settings.save();
    SERIAL_ECHOLNPGM("Z-Offset gespeichert: ", zo / 1000.0f, " mm");
    LCD_MESSAGE_F("Z-Offset gespeichert");
  #else
    UNUSED(mm);
  #endif
}

#if !HAS_MARLINUI_MENU
  void Renkforce::ask_zoffset_save(const float mm) {
    SERIAL_ECHOLNPGM("Z im Druck mit den Tasten um ", mm, " mm verstellt (nicht gespeichert)");
  }
#endif

bool Renkforce::jog(const AxisEnum axis, const float dist, const feedRate_t fr_mm_s) {
  // Same rule as the manual move of the LCD: only between G-codes (or while a pause
  // waits for the user) and only when the planner holds nothing but our own moves.
  #if ENABLED(HOST_KEEPALIVE_FEATURE)
    if (gcode.busy_state != GcodeSuite::NOT_BUSY && gcode.busy_state != GcodeSuite::PAUSED_FOR_USER) return false;
  #endif
  if (planner.has_blocks_queued() && !jogging) return false;

  if (axis == Z_AXIS) {
    if (!axis_is_trusted(Z_AXIS)) { LCD_MESSAGE_F("Zuerst Z referenzieren"); return false; }
    #if USE_Z_MAX
      if (dist > 0 && z_max_hit()) { LCD_MESSAGE_F("Z unten am Schalter"); return false; }
    #endif
    float target = current_position.z + dist;
    LIMIT(target, -float(RF_SCAN_Z_DRIVE_OVER), float(Z_MAX_POS) - 0.5f);   // RF Repetier: keys may go below Z=0
    if (ABS(target - current_position.z) < 0.0005f) return false;
    current_position.z = target;
  }
  else {
    if (thermalManager.tooColdToExtrude(active_extruder)) { LCD_MESSAGE_F("Duese zu kalt"); return false; }
    current_position.e += dist;
  }
  jogging = true;
  line_to_current_position(fr_mm_s);
  return true;
}

// Pause or Continue key held down right now (raw read): aborts the DMS tools (dmstools.cpp)
bool Renkforce::abort_key() {
  return !READ(RF_KEY_PAUSE_PIN) || !READ(RF_KEY_CONTINUE_PIN);
}

void Renkforce::flow_reset() {
  dyn_flow = dyn_feed = 1.0f;
  const uint8_t e = active_extruder;
  if (planner.flow_percentage[e] == flow_set_pct) planner.set_flow(e, user_flow_pct);
  if (feedrate_percentage == feed_set_pct) feedrate_percentage = user_feed_pct;
  flow_set_pct = planner.flow_percentage[e];
  feed_set_pct = feedrate_percentage;
}

void Renkforce::handle_keys(const millis_t ms) {
  // synchronize() in z_drive_stop() / jog waits in idle(), which calls us again: do not nest
  static bool busy;
  if (busy) return;
  busy = true;
  handle_keys_now(ms);
  busy = false;
}

void Renkforce::handle_keys_now(const millis_t ms) {
  // debounce: a change must be seen twice in a row (10 ms apart)
  const uint8_t raw = read_keys();
  const uint8_t stable = (raw == key_raw_last) ? raw : key_state;
  key_raw_last = raw;
  const uint8_t pressed = stable & ~key_state, released = key_state & ~stable;
  key_state = stable;

  if (jogging && !planner.has_blocks_queued()) jogging = false;

  const bool printing = printing_now();

  for (uint8_t k = 0; k < K_COUNT; ++k) {
    if (TEST(pressed, k)) { key_down_ms[k] = ms; key_holding[k] = false; }
  }
  // menu keys up / down / right (debounced the same way)
  const uint8_t mraw = read_menu_keys();
  const uint8_t mstable = (mraw == menu_key_raw_last) ? mraw : menu_key_state;
  menu_key_raw_last = mraw;
  const uint8_t mpressed = mstable & ~menu_key_state;
  menu_key_state = mstable;

  if (pressed || mpressed) ui.chirp();   // short, soft key tone on every key (menu Tastenton, M3924 K)

  // Z keys like RF Repetier (moveZAction): Z_UP moves the bed up (Z smaller), Z_DOWN moves it down.
  //  - mod page of the status screen: Z offset -/+ 5 um (zOffsetMinusAction / zOffsetPlusAction)
  //  - printing: single steps (babystep 0.01 mm)
  //  - otherwise: the bed moves as long as the key is held (MOVE_MODE_SINGLE_MOVE), also without homing;
  //    a short tap is a short move (starts at once, stops on release), like RF Repetier
  for (uint8_t i = 0; i < 2; ++i) {
    const uint8_t k = i ? K_Z_DOWN : K_Z_UP;
    const int8_t dir = i ? 1 : -1;
    if (TEST(pressed, k)) {
      #if HAS_MARLINUI_HD44780
        const bool mod_page = ui.on_status_screen() && status_page == 1;
      #else
        constexpr bool mod_page = false;
      #endif
      if (mod_page) {
        #if HAS_M206_COMMAND
          // RF Repetier Z offset: Z_DOWN = bed lower = zO bigger = home offset smaller
          float zo = -home_offset.z * 1000.0f + dir * (RF_KEY_Z_OFFSET_UM);
          if (ABS(zo) < (RF_KEY_Z_OFFSET_UM)) zo = 0;   // pass through 0 exactly
          LIMIT(zo, -10000.0f, 10000.0f);
          set_home_offset(Z_AXIS, -zo / 1000.0f);
          zo_dirty = true;
        #endif
      }
      else if (printing) {
        #if ENABLED(BABYSTEPPING)
          babystep.add_mm(Z_AXIS, dir * (RF_KEY_Z_BABYSTEP));
          key_babystep_mm += dir * (RF_KEY_Z_BABYSTEP);
        #endif
      }
      else
        z_drive_start(dir);   // between Z 0 (switch) and Z max, never beyond
    }
    if (TEST(released, k) && z_driving) z_drive_stop();
  }
  if (zo_dirty && !printingIsActive()) { zo_dirty = false; ::settings.save(); }

  // E keys: short press 2 mm, held: extrude until released (needs a hot nozzle)
  for (uint8_t i = 0; i < 2; ++i) {
    const uint8_t k = i ? K_E_FWD : K_E_REV;
    const int8_t dir = i ? 1 : -1;
    if (printing) continue;
    if (TEST(pressed, k))
      jog(E_AXIS, dir * (RF_KEY_E_STEP), RF_KEY_E_SPEED);
    else if (TEST(stable, k) && ELAPSED(ms, key_down_ms[k] + RF_KEY_E_HOLD_MS)) {
      key_holding[k] = true;
      if (planner.movesplanned() < 3) jog(E_AXIS, dir * RF_KEY_E_SPEED * 0.25f, RF_KEY_E_SPEED);
    }
    if (TEST(released, k) && key_holding[k] && jogging) {
      planner.quick_stop();
      set_current_from_steppers_for_axis(ALL_AXES_ENUM);
      sync_plan_position();
      jogging = false;
    }
  }

  if (TEST(pressed, K_PAUSE)) pause_print(false);
  if (TEST(pressed, K_CONT)) continue_print();
}

#endif // RENKFORCE_RF
