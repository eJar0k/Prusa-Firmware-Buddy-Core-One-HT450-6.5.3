/**
 * Marlin 3D Printer Firmware
 * Copyright (c) 2019 MarlinFirmware [https://github.com/MarlinFirmware/Marlin]
 *
 * Based on Sprinter and grbl.
 * Copyright (c) 2011 Camiel Gubbels / Erik van der Zalm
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
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */
#pragma once

#define REVERSE_TEMP_SENSOR_RANGE_1010 1

/// 10-bit ADC reading (0 - 1024, with fractions) of a PT1000 with a 1k pullup resistor
/// IEC 60751, valid for 0 to 850 °C
constexpr double pt1000_1k_adc(double celsius) {
  const double resistance = 1000.0 * (1.0 + 3.9083e-3 * celsius - 5.775e-7 * celsius * celsius);
  return 1024.0 * resistance / (resistance + 1000.0);
}

#define PT1000_1K_ROW(CELSIUS) { OV(pt1000_1k_adc(CELSIUS)), CELSIUS }

// PT1000 temperature sensor with 1k pullup resistor
// HT450: OV() keeps 1/16 of a count, so the values are not rounded to whole counts here: at 400 °C
// one count is more than 3 °C.
constexpr short temptable_1010[][2] PROGMEM = {
  PT1000_1K_ROW(  0),
  PT1000_1K_ROW( 25),
  PT1000_1K_ROW( 50),
  PT1000_1K_ROW( 75),
  PT1000_1K_ROW(100),
  PT1000_1K_ROW(125),
  PT1000_1K_ROW(150),
  PT1000_1K_ROW(175),
  PT1000_1K_ROW(200),
  PT1000_1K_ROW(225),
  PT1000_1K_ROW(250),
  PT1000_1K_ROW(275),
  PT1000_1K_ROW(300),
  PT1000_1K_ROW(325),
  PT1000_1K_ROW(350),
  PT1000_1K_ROW(375),
  PT1000_1K_ROW(400),
  PT1000_1K_ROW(425),
  PT1000_1K_ROW(450),
  // Above the operating range. The lookup saturates at the last entry, so the table has to continue
  // above the HT hotend max nozzle temperature (465 °C). Without these the MAXTEMP threshold
  // collapses to the last entry, or is never reached.
  PT1000_1K_ROW(475),
  PT1000_1K_ROW(500)
};
