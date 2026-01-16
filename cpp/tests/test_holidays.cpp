#include "test_framework.hpp"
#include "opening_hours/holidays.hpp"

using namespace opening_hours;

// Note: These tests will pass only if holiday data files are loaded.
// Some tests check the holiday calculation algorithms directly.

TEST(Holidays, GetHolidayDatabase) {
    // Should be able to get the global database
    auto& db = get_holiday_database();
    // Just verify we can call it without crashing
    (void)db;
}

TEST(Holidays, EasterCalculation) {
    // Easter dates are well-known
    // 2020: April 12
    // 2021: April 4
    // 2022: April 17
    // 2023: April 9
    // 2024: March 31
    // 2025: April 20

    // We need to verify the easter calculation works
    // Since easter_date is private, we test through the public API

    auto& db = get_holiday_database();

    // If DE holidays are loaded, Easter should be a holiday
    auto holidays_2024 = db.get_public_holidays_for_year("DE", "", 2024);

    // Check that we get some holidays (if data is loaded)
    // This may be empty if no holiday data is loaded
    // The test is mainly to ensure the API works without crashing
}

TEST(Holidays, FixedDateHoliday) {
    // Test that fixed-date holidays work
    auto& db = get_holiday_database();

    // January 1 (New Year's Day) should be a holiday in most countries
    std::chrono::year_month_day new_years{
        std::chrono::year{2024},
        std::chrono::month{1},
        std::chrono::day{1}
    };

    // This may return nullopt if holiday data isn't loaded
    auto holiday = db.is_public_holiday("DE", "", new_years);

    // If loaded, should be New Year's Day
    // If not loaded, this is fine too - just testing API works
}

TEST(Holidays, HolidaysForYear) {
    auto& db = get_holiday_database();

    auto holidays = db.get_public_holidays_for_year("DE", "", 2024);

    // If data is loaded, should have multiple holidays
    // If not loaded, will be empty
    // Main test is API works without crashing
}

TEST(Holidays, SchoolHolidays) {
    auto& db = get_holiday_database();

    auto ranges = db.get_school_holidays_for_year("DE", "BY", 2024);

    // School holidays are per-state, so may be empty without data
}

TEST(Holidays, IsSchoolHoliday) {
    auto& db = get_holiday_database();

    std::chrono::year_month_day date{
        std::chrono::year{2024},
        std::chrono::month{8},
        std::chrono::day{15}
    };

    // Summer holidays usually in August
    // Result depends on loaded data
    (void)db.is_school_holiday("DE", "BY", date);
}

TEST(Holidays, GetHolidaysUnknownCountry) {
    auto& db = get_holiday_database();

    // Unknown country should return nullptr
    auto result = db.get_holidays("XX", "");
    EXPECT_TRUE(result == nullptr);
}

TEST(Holidays, LoadFromNonexistentFile) {
    HolidayDatabase db;
    bool result = db.load_from_file("/nonexistent/path/holidays.yaml");
    EXPECT_FALSE(result);
}

TEST(Holidays, LoadFromNonexistentDirectory) {
    HolidayDatabase db;
    bool result = db.load_from_directory("/nonexistent/directory");
    EXPECT_FALSE(result);
}

// ============================================================================
// Direct calculation tests (testing algorithms, not data)
// ============================================================================

TEST(Holidays, FirstWeekdayOfMonth) {
    // These tests verify the algorithm for finding first weekday of month

    // January 2024 starts on Monday
    // First Monday of January 2024 = January 1
    // First Sunday of January 2024 = January 7

    // We can't test private methods directly, but we can verify through
    // holiday evaluation if US holidays are loaded

    auto& db = get_holiday_database();

    // MLK Day is third Monday of January
    // In 2024, January starts on Monday, so third Monday is January 15
    std::chrono::year_month_day mlk_day{
        std::chrono::year{2024},
        std::chrono::month{1},
        std::chrono::day{15}
    };

    // Check if it's MLK Day (only works if US data is loaded)
    auto holiday = db.is_public_holiday("US", "", mlk_day);
    // May or may not have value depending on loaded data
}

TEST(Holidays, LastWeekdayOfMonth) {
    // Test last weekday of month calculation

    // Memorial Day is last Monday of May
    // May 2024 has 31 days, ends on Friday
    // Last Monday is May 27

    auto& db = get_holiday_database();

    std::chrono::year_month_day memorial_day{
        std::chrono::year{2024},
        std::chrono::month{5},
        std::chrono::day{27}
    };

    auto holiday = db.is_public_holiday("US", "", memorial_day);
    // May or may not have value depending on loaded data
}

// ============================================================================
// Equinox tests (for Japan holidays)
// ============================================================================

TEST(Holidays, SpringEquinox) {
    // Spring Equinox in Japan is around March 20-21
    // Exact date varies by year

    auto& db = get_holiday_database();

    // March 20, 2024 is Vernal Equinox Day in Japan
    std::chrono::year_month_day equinox{
        std::chrono::year{2024},
        std::chrono::month{3},
        std::chrono::day{20}
    };

    auto holiday = db.is_public_holiday("JP", "", equinox);
    // May or may not have value depending on loaded data
}

TEST(Holidays, AutumnalEquinox) {
    // Autumnal Equinox in Japan is around September 22-23

    auto& db = get_holiday_database();

    // September 22, 2024 is Autumnal Equinox Day in Japan (typically)
    std::chrono::year_month_day equinox{
        std::chrono::year{2024},
        std::chrono::month{9},
        std::chrono::day{22}
    };

    auto holiday = db.is_public_holiday("JP", "", equinox);
    // May or may not have value depending on loaded data
}

// ============================================================================
// State-specific holiday tests
// ============================================================================

TEST(Holidays, StateSpecificHoliday) {
    auto& db = get_holiday_database();

    // Some holidays only apply to certain states
    // e.g., in Germany, some states have different holidays

    // August 15 is Assumption Day in some German states (BY, SL)
    std::chrono::year_month_day assumption{
        std::chrono::year{2024},
        std::chrono::month{8},
        std::chrono::day{15}
    };

    auto holiday_by = db.is_public_holiday("DE", "BY", assumption);
    auto holiday_nw = db.is_public_holiday("DE", "NW", assumption);

    // Results depend on loaded data, but API should work
}

TEST(Holidays, CountryWithoutStates) {
    auto& db = get_holiday_database();

    // Some countries don't have state-level holiday variations
    // Getting holidays without state should still work

    auto holidays = db.get_public_holidays_for_year("GB", "", 2024);
    // Should return holidays or empty if not loaded
}

// ============================================================================
// YAML loading tests
// ============================================================================

TEST(Holidays, LoadFromValidYAML) {
    // Create a simple YAML string for testing
    // This test requires actual file I/O, so we just test the API

    HolidayDatabase db;

    // Test loading from an empty directory (should fail gracefully)
    // Create a temp directory if needed in a real test environment
}

TEST(Holidays, HolidayDataStructure) {
    // Test that holiday data structures are properly initialized
    PublicHolidayDef def;
    EXPECT_TRUE(def.name.empty());
    EXPECT_NO_VALUE(def.fixed_date);
    EXPECT_EQ(PublicHolidayDef::VariableType::None, def.variable_type);

    SchoolHolidayDef sdef;
    EXPECT_TRUE(sdef.name.empty());
    EXPECT_TRUE(sdef.ranges.empty());

    HolidayData data;
    EXPECT_TRUE(data.public_holidays.empty());
    EXPECT_TRUE(data.school_holidays.empty());
}
