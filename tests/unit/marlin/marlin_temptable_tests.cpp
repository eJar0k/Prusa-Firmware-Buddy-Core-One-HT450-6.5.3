#include <module/temperature/marlin_temptable.hpp>
#include <module/thermistor/thermistors.h>
#include <module/thermistor/thermistor_2005.h>
#include <module/thermistor/thermistor_1010.h>
#include <hotend_detect.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cmath>

TEST_CASE("marlin_temptable::MarlinTemptableRawMinMax::2005") {
    const auto &tt = temptable_2005;
    REQUIRE(marlin_temptable_is_ntc(tt));
    CHECK(marlin_temptable_lookup(tt, OV(60)) == 320);
    CHECK(marlin_temptable_lookup(tt, OV(1023)) == -30);

    // { OV(530), 160 },
    // { OV(654), 140 },
    CHECK(marlin_temptable_lookup(tt, OV(500)) < 180);
    CHECK(marlin_temptable_lookup(tt, OV(500)) > 160);

    auto minmax = MarlinTemptableRawMinMax::compute(tt, 49, 141);

    // { OV(1003), 40 },
    CHECK(minmax.is_mintemp(OV(1003)));
    CHECK(!minmax.is_maxtemp(OV(1003)));

    // { OV(993), 50 },
    CHECK(!minmax.is_mintemp(OV(993)));
    CHECK(!minmax.is_maxtemp(OV(993)));

    // { OV(654), 140 },
    CHECK(!minmax.is_mintemp(OV(654)));
    CHECK(!minmax.is_maxtemp(OV(654)));

    // { OV(530), 160 },
    CHECK(!minmax.is_mintemp(OV(530)));
    CHECK(minmax.is_maxtemp(OV(530)));
}

TEST_CASE("marlin_temptable::MarlinTemptableRawMinMax::1010") {
    const auto &tt = temptable_1010;
    REQUIRE(!marlin_temptable_is_ntc(tt));
    CHECK(marlin_temptable_lookup(tt, OV(pt1000_1k_adc(225))) == 225);
    CHECK(marlin_temptable_lookup(tt, OV(pt1000_1k_adc(375))) == 375);

    // { OV( 626), 150 },
    // { OV( 640), 175 },
    CHECK(marlin_temptable_lookup(tt, OV(630)) > 150);
    CHECK(marlin_temptable_lookup(tt, OV(630)) < 175);

    auto minmax = MarlinTemptableRawMinMax::compute(tt, 51, 174);

    // { OV( 557),  50 },
    CHECK(minmax.is_mintemp(OV(557)));
    CHECK(!minmax.is_maxtemp(OV(557)));

    //  { OV( 577),  75 },
    CHECK(!minmax.is_mintemp(OV(577)));
    CHECK(!minmax.is_maxtemp(OV(577)));

    // { OV( 626), 150 },
    CHECK(!minmax.is_mintemp(OV(626)));
    CHECK(!minmax.is_maxtemp(OV(626)));

    // { OV( 640), 175 },
    CHECK(!minmax.is_mintemp(OV(640)));
    CHECK(minmax.is_maxtemp(OV(640)));
}

TEST_CASE("marlin_temptable::1010 follows IEC 60751 between the entries") {
    // OV() resolution is 0.2 °C at 450 °C, the rest is the linear interpolation over 25 °C
    for (int celsius = 0; celsius <= 500; celsius++) {
        INFO(celsius);
        CHECK(std::abs(marlin_temptable_lookup(temptable_1010, OV(pt1000_1k_adc(celsius))) - celsius) < 0.5f);
    }
}

TEST_CASE("marlin_temptable::MarlinTemptableRawMinMax::1010 HT safety threshold") {
    // The lookup saturates at the last entry of the table. The table must extend above the HT hotend
    // max nozzle temperature, otherwise compute() puts raw_max to the last entry and MAXTEMP fires
    // too early or never.
    const auto &tt = temptable_1010;
    constexpr int max_temp = ht_hotend_max_nozzle_temp;
    constexpr int max_target = max_temp - 15; // HEATER_MAXTEMP_SAFETY_MARGIN
    REQUIRE(max_target == 450);
    REQUIRE(tt[std::size(tt) - 1][1] > max_temp);

    auto minmax = MarlinTemptableRawMinMax::compute(tt, 5, max_temp);

    // The highest settable target must NOT trigger MAXTEMP, not even with an overshoot
    CHECK(!minmax.is_maxtemp(OV(pt1000_1k_adc(max_target))));
    CHECK(!minmax.is_maxtemp(OV(pt1000_1k_adc(max_target + 10))));

    // Anything above the max temperature must trigger, including an open sensor
    CHECK(minmax.is_maxtemp(OV(pt1000_1k_adc(max_temp + 1))));
    CHECK(minmax.is_maxtemp(OV(1023)));
}

TEST_CASE("hotend_detect: a hot PT1000 is never taken for a clear NTC") {
    // Mirrors detect_hotend() in tools_xbuddy.cpp
    constexpr uint16_t detection_margin = 12;
    const auto pt1000_range = MarlinTemptableRawMinMax::compute(temptable_1010, 0, ht_hotend_max_nozzle_temp);
    const auto ntc_range = MarlinTemptableRawMinMax::compute(temptable_2005, -30, 320);
    const hotend_detect::Thresholds thresholds {
        .clear_ntc_upper = static_cast<uint16_t>(pt1000_range.raw_max / OVERSAMPLENR + detection_margin),
        .clear_ntc_lower = static_cast<uint16_t>(pt1000_range.raw_min / OVERSAMPLENR - detection_margin),
        .shorted_max = static_cast<uint16_t>(ntc_range.raw_max / OVERSAMPLENR),
        .open_min = static_cast<uint16_t>(ntc_range.raw_min / OVERSAMPLENR),
    };

    // A reset during a print, at any temperature the hotend can reach
    for (int celsius = 0; celsius <= ht_hotend_max_nozzle_temp; celsius++) {
        INFO(celsius);
        const auto adc = static_cast<uint16_t>(pt1000_1k_adc(celsius));
        CHECK(hotend_detect::detect_impl({ adc, true }, thresholds) == hotend_detect::Outputs { .is_high_temp = true, .dialog_pending = false });
    }

    // A cold NTC must still be recognised
    CHECK(hotend_detect::detect_impl({ 1013, true }, thresholds) == hotend_detect::Outputs { .is_high_temp = false, .dialog_pending = false });
}
