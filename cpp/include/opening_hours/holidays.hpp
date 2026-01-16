// Holiday definitions loader and calculator
#pragma once

#include "types.hpp"
#include <filesystem>
#include <map>
#include <unordered_map>

namespace opening_hours {

// Public holiday definition
struct PublicHolidayDef {
    std::string name;

    // Either fixed date or variable date
    std::optional<MonthDay> fixed_date;

    // Variable date types
    enum class VariableType : uint8_t {
        None,
        Easter,
        OrthodoxEaster,
        FirstWeekdayOfMonth,   // e.g., first Monday of September
        LastWeekdayOfMonth,    // e.g., last Monday of May
        NextWednesdayAfter,    // e.g., next Wednesday after Nov 16
        SpringEquinox,
        AutumnalEquinox
    };
    VariableType variable_type = VariableType::None;
    int8_t variable_param1 = 0;  // Month for weekday calculations, or offset for Easter
    int8_t variable_param2 = 0;  // Weekday (0=Su) for weekday calculations

    std::vector<std::string> only_states;  // Empty = applies to all
};

// School holiday definition (date ranges per year)
struct SchoolHolidayDef {
    std::string name;
    // year -> vector of [start_month, start_day, end_month, end_day] ranges
    std::map<int, std::vector<std::array<int8_t, 4>>> ranges;
};

// Holiday data for a country/state
struct HolidayData {
    std::vector<PublicHolidayDef> public_holidays;
    std::vector<SchoolHolidayDef> school_holidays;
    std::string state_code;
};

// Holiday database loaded from YAML files
class HolidayDatabase {
public:
    // Load holidays from a directory of YAML files
    bool load_from_directory(const std::filesystem::path& dir);

    // Load holidays from a single YAML file
    bool load_from_file(const std::filesystem::path& path);

    // Get holidays for a country/state
    [[nodiscard]] const HolidayData* get_holidays(
        std::string_view country_code,
        std::string_view state = ""
    ) const;

    // Calculate actual holiday dates for a year
    [[nodiscard]] std::vector<std::pair<std::chrono::year_month_day, std::string>>
    get_public_holidays_for_year(
        std::string_view country_code,
        std::string_view state,
        int year
    ) const;

    // Check if a date is a public holiday
    [[nodiscard]] std::optional<std::string> is_public_holiday(
        std::string_view country_code,
        std::string_view state,
        std::chrono::year_month_day date
    ) const;

    // Get school holiday ranges for a year
    [[nodiscard]] std::vector<std::pair<std::chrono::year_month_day, std::chrono::year_month_day>>
    get_school_holidays_for_year(
        std::string_view country_code,
        std::string_view state,
        int year
    ) const;

    // Check if a date is during school holidays
    [[nodiscard]] bool is_school_holiday(
        std::string_view country_code,
        std::string_view state,
        std::chrono::year_month_day date
    ) const;

private:
    // Country code -> country-wide holidays + state -> state-specific holidays
    std::unordered_map<std::string, HolidayData> country_holidays_;
    std::unordered_map<std::string, std::unordered_map<std::string, HolidayData>> state_holidays_;

    // Calculate Easter Sunday for a year (Gregorian calendar)
    [[nodiscard]] static std::chrono::year_month_day easter_date(int year);

    // Calculate Orthodox Easter for a year
    [[nodiscard]] static std::chrono::year_month_day orthodox_easter_date(int year);

    // Calculate spring equinox (for Japan)
    [[nodiscard]] static std::chrono::year_month_day spring_equinox(int year);

    // Calculate autumnal equinox (for Japan)
    [[nodiscard]] static std::chrono::year_month_day autumnal_equinox(int year);

    // First weekday of month (e.g., first Monday of January)
    [[nodiscard]] static std::chrono::year_month_day first_weekday_of_month(
        int year, int month, int weekday
    );

    // Last weekday of month (e.g., last Monday of May)
    [[nodiscard]] static std::chrono::year_month_day last_weekday_of_month(
        int year, int month, int weekday
    );

    // Parse YAML content
    bool parse_yaml_content(std::string_view content, std::string_view country_code);
};

// Global holiday database instance
HolidayDatabase& get_holiday_database();

}  // namespace opening_hours
