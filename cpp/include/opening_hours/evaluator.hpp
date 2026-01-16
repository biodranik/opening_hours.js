// Rule evaluation engine for opening_hours
#pragma once

#include "holidays.hpp"
#include "parser.hpp"
#include "sun_calc.hpp"
#include "types.hpp"

namespace opening_hours {

// Evaluator for parsed opening_hours rules
class Evaluator {
public:
    Evaluator(std::vector<Rule> rules, Location location);

    // Get state at a specific time
    [[nodiscard]] StateResult get_state(TimePoint time) const;

    // Get state as string ("open", "closed", "unknown")
    [[nodiscard]] std::string get_state_string(TimePoint time, bool past_tense = false) const;

    // Check if open at time
    [[nodiscard]] bool is_open(TimePoint time) const;

    // Check if unknown at time
    [[nodiscard]] bool is_unknown(TimePoint time) const;

    // Get comment at time
    [[nodiscard]] std::optional<std::string> get_comment(TimePoint time) const;

    // Get next state change after time
    [[nodiscard]] std::optional<TimePoint> get_next_change(
        TimePoint time,
        TimePoint max_time = {}
    ) const;

    // Get open intervals in a time range
    [[nodiscard]] std::vector<OpenInterval> get_open_intervals(
        TimePoint from,
        TimePoint to
    ) const;

    // Get total open/unknown duration in milliseconds
    [[nodiscard]] std::pair<int64_t, int64_t> get_open_duration(
        TimePoint from,
        TimePoint to
    ) const;

    // Get the matching rule index for a time
    [[nodiscard]] int get_matching_rule(TimePoint time) const;

    // Check if schedule is stable week-to-week
    [[nodiscard]] bool is_week_stable() const;

    // Prettify the rules back to a string
    [[nodiscard]] std::string prettify() const;

private:
    std::vector<Rule> rules_;
    Location location_;
    HolidayDatabase* holidays_;
    bool week_stable_ = true;

    // Internal state evaluation
    struct EvalResult {
        bool matches;
        std::optional<TimePoint> next_change;
        std::optional<std::string> comment;
    };

    // Check if a date matches a rule's date selectors
    [[nodiscard]] EvalResult evaluate_date_selectors(
        const Rule& rule,
        std::chrono::year_month_day date
    ) const;

    // Check if a time matches a rule's time selectors
    [[nodiscard]] EvalResult evaluate_time_selectors(
        const Rule& rule,
        TimePoint time
    ) const;

    // Individual selector evaluations
    [[nodiscard]] EvalResult evaluate_year_selector(
        const YearRange& selector,
        int year
    ) const;

    [[nodiscard]] EvalResult evaluate_date_range(
        const DateRange& selector,
        std::chrono::year_month_day date
    ) const;

    [[nodiscard]] EvalResult evaluate_weekday_selector(
        const WeekdayRange& selector,
        std::chrono::year_month_day date
    ) const;

    [[nodiscard]] EvalResult evaluate_holiday_selector(
        const HolidaySelector& selector,
        std::chrono::year_month_day date
    ) const;

    [[nodiscard]] EvalResult evaluate_time_range(
        const TimeRange& selector,
        TimePoint time,
        std::chrono::year_month_day date
    ) const;

    // Resolve variable time (sunrise, sunset, etc.) to minutes
    [[nodiscard]] int16_t resolve_time_value(
        const TimeValue& tv,
        std::chrono::year_month_day date
    ) const;

    // Helper to get date from time point
    [[nodiscard]] static std::chrono::year_month_day to_date(TimePoint tp);

    // Helper to get minutes from midnight
    [[nodiscard]] static int16_t minutes_from_midnight(TimePoint tp);

    // Helper to create time point from date and minutes
    [[nodiscard]] static TimePoint from_date_minutes(
        std::chrono::year_month_day date,
        int16_t minutes
    );

    // Helper to calculate the nth weekday in a month
    [[nodiscard]] static std::optional<std::chrono::year_month_day> calculate_nth_weekday(
        int year, int month, int weekday, int nth
    );
};

}  // namespace opening_hours
