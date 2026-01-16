// C++23 port of opening_hours.js
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace opening_hours {

// Time types using C++20 chrono
using Clock = std::chrono::system_clock;
using TimePoint = Clock::time_point;
using Minutes = std::chrono::minutes;
using Days = std::chrono::days;

// Location for sunrise/sunset and holiday calculations
struct Location {
    double latitude = 0.0;
    double longitude = 0.0;
    std::string country_code;
    std::string state;
    std::string timezone;  // IANA timezone name, e.g., "Europe/Berlin"
};

// Parsing mode
enum class Mode : uint8_t {
    TimeRanges = 0,      // opening_hours (default)
    PointsInTime = 1,    // collection_times
    Both = 2             // service_times
};

// State of a facility
enum class State : uint8_t {
    Closed = 0,
    Open = 1,
    Unknown = 2
};

// Token types from lexer
enum class TokenType : uint8_t {
    // Literals
    Number,
    Year,

    // Time-related
    TimeSep,        // ':'
    TimeVar,        // sunrise, sunset, dawn, dusk

    // Date selectors
    Weekday,        // Mo, Tu, We, Th, Fr, Sa, Su
    Month,          // Jan, Feb, ..., Dec
    Week,           // week keyword
    Holiday,        // PH, SH
    Event,          // easter
    CalcDay,        // day, days (for offsets)

    // State keywords
    StateKeyword,   // open, closed, off, unknown

    // Operators and separators
    RangeSep,       // '-'
    ListSep,        // ','
    RuleSep,        // ';'
    FallbackSep,    // '||'
    Plus,           // '+'
    Slash,          // '/'
    OpenParen,      // '('
    CloseParen,     // ')'
    OpenBracket,    // '['
    CloseBracket,   // ']'
    Colon,          // ':' as separator for readability

    // Special
    TwentyFourSeven, // 24/7
    Comment,         // "quoted string"

    End,
    Invalid
};

// Token from lexer
struct Token {
    TokenType type = TokenType::Invalid;
    std::variant<int32_t, std::string_view> value;
    size_t position = 0;  // Position in source string

    [[nodiscard]] int32_t as_int() const {
        return std::get<int32_t>(value);
    }

    [[nodiscard]] std::string_view as_string() const {
        return std::get<std::string_view>(value);
    }

    [[nodiscard]] bool is(TokenType t) const { return type == t; }
    [[nodiscard]] bool is_any_of(std::initializer_list<TokenType> types) const {
        for (auto t : types) if (type == t) return true;
        return false;
    }
};

// Time value (minutes from midnight, or variable like sunrise)
struct TimeValue {
    enum class Type : uint8_t {
        Fixed,      // Fixed time in minutes
        Sunrise,
        Sunset,
        Dawn,
        Dusk
    };

    Type type = Type::Fixed;
    int16_t minutes = 0;      // Minutes from midnight (or offset for variable)
    bool open_end = false;    // true for "10:00+"

    static TimeValue fixed(int16_t mins) { return {Type::Fixed, mins, false}; }
    static TimeValue sunrise(int16_t offset = 0) { return {Type::Sunrise, offset, false}; }
    static TimeValue sunset(int16_t offset = 0) { return {Type::Sunset, offset, false}; }
    static TimeValue dawn(int16_t offset = 0) { return {Type::Dawn, offset, false}; }
    static TimeValue dusk(int16_t offset = 0) { return {Type::Dusk, offset, false}; }
};

// Time range (e.g., 10:00-18:00)
struct TimeRange {
    TimeValue start;
    TimeValue end;
    bool wraps_midnight = false;  // e.g., 22:00-02:00
};

// Weekday constraint (e.g., Mo[1] for first Monday)
struct WeekdayConstraint {
    int8_t weekday;  // 0=Su, 1=Mo, ..., 6=Sa
    std::vector<int8_t> nth;  // e.g., [1, -1] for first and last
};

// Weekday range (e.g., Mo-Fr)
struct WeekdayRange {
    int8_t start;  // 0-6
    int8_t end;    // 0-6
    std::vector<WeekdayConstraint> constraints;  // For Mo[1,3]
};

// Month-day (e.g., Jan 15)
struct MonthDay {
    int8_t month;  // 0-11
    int8_t day;    // 1-31
};

// Month range (Jan-Mar)
struct MonthRange {
    int8_t start;  // 0-11
    int8_t end;    // 0-11
};

// Week range (week 01-10)
struct WeekRange {
    int8_t start;  // 1-53
    int8_t end;    // 1-53
};

// N-th weekday in a month (e.g., Nov Th[4] = 4th Thursday in November)
struct NthWeekday {
    int8_t month;       // 0-11
    int8_t weekday;     // 0=Su, 1=Mo, ..., 6=Sa
    int8_t nth;         // 1-5 or -1 to -5 (negative = from end)
    int8_t day_offset;  // +/- days after the n-th weekday
};

// Range of n-th weekdays (e.g., Mar Su[-1]-Oct Su[-1])
struct NthWeekdayRange {
    int8_t start_month;
    int8_t start_weekday;
    int8_t start_nth;
    int8_t start_day_offset;
    int8_t end_month;
    int8_t end_weekday;
    int8_t end_nth;
    int8_t end_day_offset;
};

// Date range for month/day selectors
struct DateRange {
    enum class Type : uint8_t {
        MonthRange,        // Jan-Mar
        MonthDayRange,     // Jan 1 - Mar 15
        MonthDayPlus,      // Jan 1+ (open-ended)
        Easter,            // easter +3 days
        WeekRange,         // week 01-10
        NthWeekday,        // Nov Th[4]
        NthWeekdayRange    // Mar Su[-1]-Oct Su[-1]
    };

    Type type;
    std::variant<
        MonthRange,                          // MonthRange: start_month, end_month
        std::pair<MonthDay, MonthDay>,       // MonthDayRange/MonthDayPlus
        int8_t,                               // Easter offset in days
        WeekRange,                            // WeekRange: start_week, end_week
        NthWeekday,                           // NthWeekday
        NthWeekdayRange                       // NthWeekdayRange
    > value;
    int8_t step = 1;  // For week 01-10/2
};

// Year range (e.g., 2020-2025)
struct YearRange {
    int16_t start;
    int16_t end;
    int8_t step = 1;
};

// Holiday selector
struct HolidaySelector {
    enum class Type : uint8_t {
        PublicHoliday,   // PH
        SchoolHoliday    // SH
    };

    Type type;
    int8_t offset_days = 0;  // For "PH +1 day"
};

// A single rule in the opening_hours value
struct Rule {
    // Date selectors (all must match - AND logic)
    std::vector<YearRange> years;
    std::vector<DateRange> dates;
    std::vector<int8_t> weeks;  // Week numbers
    std::vector<WeekdayRange> weekdays;
    std::vector<HolidaySelector> holidays;

    // Time selectors
    std::vector<TimeRange> times;

    // Rule properties
    State state = State::Open;
    std::optional<std::string> comment;
    bool is_fallback = false;      // Preceded by ||
    bool is_additional = false;    // Preceded by ,

    // For midnight-wrapping times, we create a shadow rule
    bool is_wrapped_rule = false;
};

// Result of state evaluation
struct StateResult {
    State state;
    std::optional<TimePoint> next_change;
    std::optional<std::string> comment;
    int rule_index = -1;  // Which rule matched
};

// Open interval for getOpenIntervals
struct OpenInterval {
    TimePoint start;
    TimePoint end;
    State state;
    std::optional<std::string> comment;
};

// Configuration for parsing
struct Config {
    Mode mode = Mode::TimeRanges;
    bool warn_for_ph_missing = true;
    std::string tag_key;  // e.g., "opening_hours"
};

// Warning/Error from parsing
struct ParseWarning {
    size_t position;
    std::string message;
    int rule_index = -1;
};

}  // namespace opening_hours
