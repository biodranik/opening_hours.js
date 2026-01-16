#include "test_framework.hpp"
#include "opening_hours/sun_calc.hpp"

using namespace opening_hours;

// Test data based on known sunrise/sunset times
// These are approximate and may vary by a few minutes due to algorithm differences

// Berlin coordinates: 52.52°N, 13.405°E
constexpr double kBerlinLat = 52.52;
constexpr double kBerlinLon = 13.405;

// New York coordinates: 40.7128°N, 74.0060°W
constexpr double kNewYorkLat = 40.7128;
constexpr double kNewYorkLon = -74.0060;

// Sydney coordinates: 33.8688°S, 151.2093°E
constexpr double kSydneyLat = -33.8688;
constexpr double kSydneyLon = 151.2093;

TEST(SunCalc, BerlinSummerSolstice) {
    // June 21, 2024 (around summer solstice)
    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{6},
        std::chrono::day{21}
    };

    auto times = SunCalc::calculate(date, kBerlinLat, kBerlinLon, 120);  // UTC+2

    // Berlin sunrise around 04:45, sunset around 21:33 in late June
    EXPECT_HAS_VALUE(times.sunrise);
    EXPECT_HAS_VALUE(times.sunset);

    // Check that sunrise is in the morning and sunset in the evening
    auto sunrise_mins = SunCalc::get_event_minutes(
        date, kBerlinLat, kBerlinLon, TimeValue::Type::Sunrise, 120
    );
    auto sunset_mins = SunCalc::get_event_minutes(
        date, kBerlinLat, kBerlinLon, TimeValue::Type::Sunset, 120
    );

    // Sunrise should be roughly between 4:30 and 5:30
    EXPECT_GT(sunrise_mins, 4 * 60);      // After 04:00
    EXPECT_LT(sunrise_mins, 6 * 60);      // Before 06:00

    // Sunset should be roughly between 21:00 and 22:00
    EXPECT_GT(sunset_mins, 21 * 60);      // After 21:00
    EXPECT_LT(sunset_mins, 22 * 60);      // Before 22:00
}

TEST(SunCalc, BerlinWinterSolstice) {
    // December 21, 2024 (around winter solstice)
    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{12},
        std::chrono::day{21}
    };

    auto times = SunCalc::calculate(date, kBerlinLat, kBerlinLon, 60);  // UTC+1

    EXPECT_HAS_VALUE(times.sunrise);
    EXPECT_HAS_VALUE(times.sunset);

    auto sunrise_mins = SunCalc::get_event_minutes(
        date, kBerlinLat, kBerlinLon, TimeValue::Type::Sunrise, 60
    );
    auto sunset_mins = SunCalc::get_event_minutes(
        date, kBerlinLat, kBerlinLon, TimeValue::Type::Sunset, 60
    );

    // Berlin sunrise around 08:15, sunset around 15:55 in late December
    EXPECT_GT(sunrise_mins, 7 * 60 + 30);  // After 07:30
    EXPECT_LT(sunrise_mins, 9 * 60);       // Before 09:00

    EXPECT_GT(sunset_mins, 15 * 60 + 30);  // After 15:30
    EXPECT_LT(sunset_mins, 16 * 60 + 30);  // Before 16:30
}

TEST(SunCalc, NewYorkEquinox) {
    // March 20, 2024 (around vernal equinox)
    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{3},
        std::chrono::day{20}
    };

    auto times = SunCalc::calculate(date, kNewYorkLat, kNewYorkLon, -240);  // UTC-4

    EXPECT_HAS_VALUE(times.sunrise);
    EXPECT_HAS_VALUE(times.sunset);

    auto sunrise_mins = SunCalc::get_event_minutes(
        date, kNewYorkLat, kNewYorkLon, TimeValue::Type::Sunrise, -240
    );
    auto sunset_mins = SunCalc::get_event_minutes(
        date, kNewYorkLat, kNewYorkLon, TimeValue::Type::Sunset, -240
    );

    // Around equinox, sunrise ~7:00, sunset ~19:00
    EXPECT_GT(sunrise_mins, 6 * 60);       // After 06:00
    EXPECT_LT(sunrise_mins, 8 * 60);       // Before 08:00

    EXPECT_GT(sunset_mins, 18 * 60 + 30);  // After 18:30
    EXPECT_LT(sunset_mins, 20 * 60);       // Before 20:00
}

TEST(SunCalc, SouthernHemisphere) {
    // December 21, 2024 (summer in southern hemisphere)
    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{12},
        std::chrono::day{21}
    };

    auto times = SunCalc::calculate(date, kSydneyLat, kSydneyLon, 660);  // UTC+11

    EXPECT_HAS_VALUE(times.sunrise);
    EXPECT_HAS_VALUE(times.sunset);

    auto sunrise_mins = SunCalc::get_event_minutes(
        date, kSydneyLat, kSydneyLon, TimeValue::Type::Sunrise, 660
    );
    auto sunset_mins = SunCalc::get_event_minutes(
        date, kSydneyLat, kSydneyLon, TimeValue::Type::Sunset, 660
    );

    // Sydney in summer: sunrise ~05:40, sunset ~20:05
    EXPECT_GT(sunrise_mins, 5 * 60);       // After 05:00
    EXPECT_LT(sunrise_mins, 7 * 60);       // Before 07:00

    EXPECT_GT(sunset_mins, 19 * 60);       // After 19:00
    EXPECT_LT(sunset_mins, 21 * 60);       // Before 21:00
}

TEST(SunCalc, DawnAndDusk) {
    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{6},
        std::chrono::day{15}
    };

    auto times = SunCalc::calculate(date, kBerlinLat, kBerlinLon, 120);

    // Dawn should be before sunrise
    EXPECT_HAS_VALUE(times.dawn);
    EXPECT_HAS_VALUE(times.sunrise);
    EXPECT_LT(*times.dawn, *times.sunrise);

    // Dusk should be after sunset
    EXPECT_HAS_VALUE(times.sunset);
    EXPECT_HAS_VALUE(times.dusk);
    EXPECT_GT(*times.dusk, *times.sunset);

    // Solar noon should be around midday
    EXPECT_HAS_VALUE(times.solar_noon);
    auto noon_mins = std::chrono::duration_cast<std::chrono::minutes>(
        *times.solar_noon - std::chrono::sys_days{date}
    ).count();
    EXPECT_GT(noon_mins, 11 * 60);  // After 11:00
    EXPECT_LT(noon_mins, 14 * 60);  // Before 14:00
}

TEST(SunCalc, OrderOfEvents) {
    // All events should occur in order: dawn < sunrise < solar_noon < sunset < dusk
    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{6},
        std::chrono::day{15}
    };

    auto times = SunCalc::calculate(date, kNewYorkLat, kNewYorkLon, -240);

    EXPECT_HAS_VALUE(times.dawn);
    EXPECT_HAS_VALUE(times.sunrise);
    EXPECT_HAS_VALUE(times.solar_noon);
    EXPECT_HAS_VALUE(times.sunset);
    EXPECT_HAS_VALUE(times.dusk);

    EXPECT_LT(*times.dawn, *times.sunrise);
    EXPECT_LT(*times.sunrise, *times.solar_noon);
    EXPECT_LT(*times.solar_noon, *times.sunset);
    EXPECT_LT(*times.sunset, *times.dusk);
}

TEST(SunCalc, GetEventMinutes) {
    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{6},
        std::chrono::day{15}
    };

    auto dawn = SunCalc::get_event_minutes(
        date, kBerlinLat, kBerlinLon, TimeValue::Type::Dawn, 120
    );
    auto sunrise = SunCalc::get_event_minutes(
        date, kBerlinLat, kBerlinLon, TimeValue::Type::Sunrise, 120
    );
    auto sunset = SunCalc::get_event_minutes(
        date, kBerlinLat, kBerlinLon, TimeValue::Type::Sunset, 120
    );
    auto dusk = SunCalc::get_event_minutes(
        date, kBerlinLat, kBerlinLon, TimeValue::Type::Dusk, 120
    );

    // All should be valid minute values
    EXPECT_GE(dawn, 0);
    EXPECT_LT(dawn, 24 * 60);

    EXPECT_GE(sunrise, 0);
    EXPECT_LT(sunrise, 24 * 60);

    EXPECT_GE(sunset, 0);
    EXPECT_LT(sunset, 24 * 60);

    EXPECT_GE(dusk, 0);
    EXPECT_LT(dusk, 24 * 60);

    // Order should be preserved
    EXPECT_LT(dawn, sunrise);
    EXPECT_LT(sunrise, sunset);
    EXPECT_LT(sunset, dusk);
}

TEST(SunCalc, UTCTimezone) {
    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{6},
        std::chrono::day{15}
    };

    // Greenwich (0,0)
    auto times = SunCalc::calculate(date, 51.5, 0.0, 0);  // UTC

    EXPECT_HAS_VALUE(times.sunrise);
    EXPECT_HAS_VALUE(times.sunset);

    auto sunrise_mins = SunCalc::get_event_minutes(
        date, 51.5, 0.0, TimeValue::Type::Sunrise, 0
    );
    auto sunset_mins = SunCalc::get_event_minutes(
        date, 51.5, 0.0, TimeValue::Type::Sunset, 0
    );

    // June in London: sunrise ~04:45, sunset ~21:20 UTC
    EXPECT_GT(sunrise_mins, 4 * 60);
    EXPECT_LT(sunrise_mins, 6 * 60);

    EXPECT_GT(sunset_mins, 20 * 60);
    EXPECT_LT(sunset_mins, 22 * 60);
}

TEST(SunCalc, NegativeTimezone) {
    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{6},
        std::chrono::day{15}
    };

    // Los Angeles
    auto times = SunCalc::calculate(date, 34.05, -118.25, -420);  // UTC-7

    EXPECT_HAS_VALUE(times.sunrise);
    EXPECT_HAS_VALUE(times.sunset);

    auto sunrise_mins = SunCalc::get_event_minutes(
        date, 34.05, -118.25, TimeValue::Type::Sunrise, -420
    );
    auto sunset_mins = SunCalc::get_event_minutes(
        date, 34.05, -118.25, TimeValue::Type::Sunset, -420
    );

    // LA in June: sunrise ~05:40, sunset ~20:00
    EXPECT_GT(sunrise_mins, 5 * 60);
    EXPECT_LT(sunrise_mins, 7 * 60);

    EXPECT_GT(sunset_mins, 19 * 60);
    EXPECT_LT(sunset_mins, 21 * 60);
}

TEST(SunCalc, DifferentYears) {
    // Test that calculation works for different years
    for (int year = 2020; year <= 2030; ++year) {
        std::chrono::year_month_day date{
            std::chrono::year{year},
            std::chrono::month{6},
            std::chrono::day{21}
        };

        auto times = SunCalc::calculate(date, kBerlinLat, kBerlinLon, 120);

        EXPECT_HAS_VALUE(times.sunrise);
        EXPECT_HAS_VALUE(times.sunset);

        auto sunrise_mins = SunCalc::get_event_minutes(
            date, kBerlinLat, kBerlinLon, TimeValue::Type::Sunrise, 120
        );

        // Summer sunrise in Berlin should always be early morning
        EXPECT_GT(sunrise_mins, 4 * 60);
        EXPECT_LT(sunrise_mins, 6 * 60);
    }
}
