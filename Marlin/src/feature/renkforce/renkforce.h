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
#pragma once

/**
 * Renkforce RF1000 / RF2000 / RF2000 v2: features of the RF Repetier firmware
 *
 *  - DRV8711 stepper drivers: current (M906), microsteps (M350), status (M122)
 *  - Load cell (ADS1100) as Z probe for G29 (RF heat bed scan)
 *  - Emergency pause when the load cell force is too high (M3075)
 *  - Sense offset: lift Z in the first layer when the nozzle presses the bed (M3909)
 *  - Digit flow compensation: flow / speed depending on the extrusion pressure (M3911)
 *  - Digit Z compensation: the bed gives way by the bending of the load cell (M3920)
 *  - Emergency stop Z/E: no E steps / stop on Z moves when the force is far too high (M3076)
 *  - Start line (M3912), load filament until the load cell reacts (M3913), cold pull (M3914)
 *  - Z keys, E keys, Pause and Continue keys next to the display
 *  - Case fan (M3120 / M3121), 24V FET outputs (M3300), 230V output (M3301)
 *
 * G-codes are dispatched by rf_process_mcode() (see gcode.cpp).
 */

#include "../../inc/MarlinConfigPre.h"
#include "drv8711.h"
#include "loadcell.h"
#include "zmatrix.h"
#include "rgblight.h"

typedef struct {
  uint16_t drv_current[RF_DRV_COUNT];     // mA            M906
  uint16_t drv_microsteps[RF_DRV_COUNT];  // 1..256        M350
  int16_t  probe_trigger;                 // digits        M3050
  int16_t  pause_min, pause_max;          // digits, 0/0 = off  M3075 L H
  int16_t  pause_pos[3];                  // mm, X Y Z of the pause position (Z = min. height)
  bool     sense_auto;                    // sense offset on at every print start
  int16_t  sense_threshold;               // digits        M3909 P
  uint16_t sense_max_um;                  // um            M3909 S
  int16_t  flow_min, flow_max;            // digits        M3911 L H
  int8_t   flow_percent, feed_percent;    // %, 0 = off    M3911 S F
  uint8_t  case_fan_mode;                 // 0 auto, 1 on, 2 off  M3120 / M3121
  uint8_t  rgb_mode;                      // 0 off, 1 white, 2 auto, 3 manual  M3308
  uint8_t  rgb[5][3];                     // heating, printing, cooling, idle, manual  M3303..M3307
  bool     case_light;                    // X19 light at power on  M355
  uint8_t  hotend[EXTRUDERS];             // RF_HOTEND_V1..E3D per extruder  M3930
  bool     digit_zcomp;                   // digit Z compensation on  M3920
  int16_t  estop_min, estop_max;          // digits, 0/0 = off  M3076 S P
  bool     key_tone;                      // short tone on every key  M3924 K
  bool     melody;                        // melody at the print end  M3924 M
  uint8_t  filament[EXTRUDERS];           // index in RF_FILAMENT_CHOICES per extruder  M3931 F (menu Filament/Duese)
  uint8_t  nozzle[EXTRUDERS];             // index in RF_NOZZLE_CHOICES per extruder    M3931 D
} rf_settings_t;

// Filament and nozzle choices (menu Konfiguration -> Filament/Duese, M3931). Clone printing needs the same on both.
#define RF_FILAMENT_CHOICES { 1.75f, 2.85f, 3.00f }
#define RF_NOZZLE_CHOICES   { 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.8f, 1.0f }
#define RF_FILAMENT_COUNT 3
#define RF_NOZZLE_COUNT   7

// Hotend types like the RF Repetier menu "Sens." (thermistor fit + PID of Repetier HT2/HT3/HT4)
typedef struct { float r25, beta, shc, kp, ki, kd; } rf_hotend_t;
#define RF_HOTEND_TYPES 4

class Renkforce {
public:
  static rf_settings_t settings;
  static bool ready;                   // init() done

  // Sense offset (first layer)
  static bool sense_enabled;
  static float sense_offset;           // mm, applied as Z babysteps

  // Digit flow compensation
  static float dyn_flow, dyn_feed;     // current factors (1.0 = off)

  static void reset_settings();
  static void before_save();           // M500: take over runtime states (X19 light)
  static void apply_settings();        // after M501 / boot
  static void report_settings(const bool forReplay);

  static void init();                  // after stepper.init()
  static void idle();                  // from idle()
  #if ENABLED(RF_ZCOMP_STEPPER)
    static void zcomp_update();        // Z compensation like RF Repetier (babysteps to the matrix height at the real XY)
    static void zcomp_sync();          // update and wait until Z is there
    static int32_t zcomp_applied;      // steps given to Z by the compensation
  #endif
  static void on_homing();             // G28 start

  static void pause_print(const bool emergency);
  static void continue_print();

  static void set_case_fan_mode(const uint8_t m);
  static void set_output(const uint8_t which, const bool on);   // 1..3 = FET1..3, 0 = 230V

  // Microsteps changed: keep mm, rescale steps/mm (RF Repetier FEATURE_ADJUSTABLE_MICROSTEPS)
  static void change_microsteps(const uint8_t d, const uint16_t ms);
  static void set_hotend(const uint8_t e, const uint8_t type, const bool apply);   // M3930 / menu
  static FSTR_P hotend_name(const uint8_t type);

  static void sense_enable(const int16_t threshold, const uint16_t max_um, const bool store=true);
  static int16_t sense_threshold_now();   // setting, or the clone threshold while cloning (M605 S2)
  static int16_t sense_thr;               // threshold of the running sense offset
  static bool sense_thr_auto;             // sense_thr follows sense_threshold_now() (not set with M3909 P)
  static void sense_clone_changed();      // clone print switched: update sense_thr
  static uint8_t status_page;          // RF info page on the status screen
  static void status_page_step(const int16_t dir);
  static void draw_status();           // HD44780 status screen (RF Repetier pages)
  static void z_offset_scan();         // M3900 (hbscan.cpp)
  static void hot_z_probe(const float lo_mm, const float hi_mm, const float y_mm=NAN);   // M3901 (hbscan.cpp)
  static void heatbed_scan(const uint8_t mode);   // M3010 / G29: RF Repetier heat bed scan, 0 normal, 1 PLA, 2 ABS
  static xy_pos_t scan_grid_start();   // Marlin coordinates of the first scan point
  static xy_pos_t scan_grid_spacing();
  static void sense_disable();

  // RF Repetier DMS tools (dmstools.cpp)
  static void start_line();            // M3912 [S P E F I Y]
  static void load_filament();         // M3913 [F P]
  static void cold_pull();             // M3914 [P]
  static bool abort_key();             // Pause or Continue key pressed (also held) - for the tools above
  static void flow_reset();            // flow compensation factors back to 100 % at once
  static float filament_dia(const uint8_t e);   // mm, from the EEPROM setting (menu / M3931)
  static float nozzle_dia(const uint8_t e);     // mm
  static bool set_filament(const uint8_t e, const float mm);   // nearest choice, false: not a choice
  static bool set_nozzle(const uint8_t e, const float mm);
  static bool clone_allowed();                  // dual: same filament and same nozzle on T0 and T1
  static void clone_check();                    // clone printing on but no longer allowed: switch it off
  static void play_melody(const bool force);   // print end (M1001, M3925), only when settings.melody (or force)
  static int16_t digit_zcomp_digits;   // averaged |digits| for the digit Z compensation

  #if USE_Z_MAX
    // Z max switch (lower end of the table): the bed never moves further down
    static bool z_max_hit();
    static bool z_down_needs_guard(const_float_t z, const bool xy_move);
    static bool z_down_guarded(const_float_t z, const_feedRate_t fr_mm_s);   // true: switch reached
  #endif

  // Z wie die Z-Tasten (bis zum Ueberfahrweg unter Z 0) bzw. E; auch fuer das Menue "Hotends ausrichten Z"
  static bool jog(const AxisEnum axis, const float dist, const feedRate_t fr_mm_s);
  static void ask_zoffset_save(const float mm);   // print end: keep the Z babysteps of the keys as Z offset? (menu)
  static void zoffset_apply(const float mm);      // add mm to the Z offset (mod page value) and save

private:
  static void handle_keys(const millis_t ms);
  static void handle_keys_now(const millis_t ms);
  static void handle_sample();
  static void handle_case_fan(const millis_t ms);
  static void handle_drv_fault(const millis_t ms);
  static void handle_flow(const millis_t ms);
  static void sense_sample(const int16_t v);
  static void emergency_sample(const int16_t v);
  static void estop_sample(const int16_t v);
  static void digit_sample(const int16_t v);
  static void z_drive_start(const int8_t dir);
  static void z_drive_stop();
};

extern Renkforce rf;
extern volatile bool rf_e_skip;
extern bool rf_key_tone;          // = settings.key_tone, read by MarlinUI::chirp()   // emergency stop Z/E: the stepper ISR skips extruder steps (stepper.cpp)

bool rf_process_mcode(const uint16_t code);   // true when the M-code was handled

#if HAS_MARLINUI_MENU
  void menu_renkforce();
#endif
