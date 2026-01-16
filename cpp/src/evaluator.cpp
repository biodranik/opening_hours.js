#include "opening_hours/evaluator.hpp"

#include <algorithm>

namespace opening_hours {

namespace {

constexpr int kMinutesInDay = 24 * 60;
constexpr auto kFiveYears = std::chrono::days{366 * 5};

}  // namespace

Evaluator::Evaluator(std::vector<Rule> rules, Location location)
    : rules_(std::move(rules))
    , location_(std::move(location))
    , holidays_(&get_holiday_database()) {

    // Determine if week-stable (no year, month, holiday selectors)
    week_stable_ = std::ranges::all_of(rules_, [](const Rule& r) {
        return r.years.empty() && r.dates.empty() && r.holidays.empty();
    });
}

StateResult Evaluator::get_state(TimePoint time) const {
    StateResult result{State::Closed, std::nullopt, std::nullopt, -1};

    auto date = to_date(time);

    std::optional<TimePoint> next_change;

    // Track which rules matched by date
    std::vector<int> date_matching_rules;

    // Phase 1: Find all rules where date selectors match
    for (size_t i = 0; i < rules_.size(); ++i) {
        const auto& rule = rules_[i];

        bool date_matches = true;
        std::optional<TimePoint> rule_next_change;
        std::optional<std::string> rule_comment;

        // Check year selectors
        if (!rule.years.empty()) {
            bool any_match = false;
            for (const auto& yr : rule.years) {
                auto eval = evaluate_year_selector(yr, static_cast<int>(date.year()));
                if (eval.matches) any_match = true;
                if (!rule_next_change || (eval.next_change && *eval.next_change < *rule_next_change)) {
                    rule_next_change = eval.next_change;
                }
            }
            if (!any_match) date_matches = false;
        }

        // Check date/month selectors
        if (date_matches && !rule.dates.empty()) {
            bool any_match = false;
            for (const auto& dr : rule.dates) {
                auto eval = evaluate_date_range(dr, date);
                if (eval.matches) {
                    any_match = true;
                    if (eval.comment) rule_comment = eval.comment;
                }
                if (!rule_next_change || (eval.next_change && *eval.next_change < *rule_next_change)) {
                    rule_next_change = eval.next_change;
                }
            }
            if (!any_match) date_matches = false;
        }

        // Check week selectors
        if (date_matches && !rule.weeks.empty()) {
            // Calculate ISO week number
            auto sys_days = std::chrono::sys_days{date};
            auto ymd = std::chrono::year_month_day{sys_days};
            // Simplified: just check if current week is in list
            int day_of_year = (sys_days - std::chrono::sys_days{ymd.year()/1/1}).count() + 1;
            int week_num = (day_of_year + 6) / 7;

            bool week_matches = std::ranges::any_of(rule.weeks,
                [week_num](int8_t w) { return w == week_num; });

            if (!week_matches) date_matches = false;
        }

        // Check weekday selectors
        if (date_matches && !rule.weekdays.empty()) {
            bool any_match = false;
            for (const auto& wd : rule.weekdays) {
                auto eval = evaluate_weekday_selector(wd, date);
                if (eval.matches) any_match = true;
                if (!rule_next_change || (eval.next_change && *eval.next_change < *rule_next_change)) {
                    rule_next_change = eval.next_change;
                }
            }
            if (!any_match) date_matches = false;
        }

        // Check holiday selectors
        if (date_matches && !rule.holidays.empty()) {
            bool any_match = false;
            for (const auto& h : rule.holidays) {
                auto eval = evaluate_holiday_selector(h, date);
                if (eval.matches) {
                    any_match = true;
                    if (eval.comment) rule_comment = eval.comment;
                }
                if (!rule_next_change || (eval.next_change && *eval.next_change < *rule_next_change)) {
                    rule_next_change = eval.next_change;
                }
            }
            if (!any_match) date_matches = false;
        }

        // Track next change from date selectors
        if (rule_next_change && (!next_change || *rule_next_change < *next_change)) {
            next_change = rule_next_change;
        }

        // If date matches, add to list (handle rule overwriting)
        if (date_matches) {
            // Additional rules don't clear previous matches
            if (!rule.is_additional && !rule.is_fallback) {
                date_matching_rules.clear();
            }
            date_matching_rules.push_back(static_cast<int>(i));

            // Store comment from date selector
            if (rule_comment && !result.comment) {
                result.comment = rule_comment;
            }
        }
    }

    // Phase 2: Check time selectors for matching date rules
    for (int rule_idx : date_matching_rules) {
        const auto& rule = rules_[rule_idx];

        if (rule.times.empty()) {
            // No time selector means whole day matches
            result.state = rule.state;
            result.rule_index = rule_idx;

            if (rule.comment) {
                result.comment = rule.comment;
            }

            // Next change is start of next day
            auto tomorrow = std::chrono::sys_days{date} + std::chrono::days{1};
            if (!next_change || tomorrow < *next_change) {
                next_change = tomorrow;
            }
        } else {
            // Check each time range
            for (const auto& tr : rule.times) {
                auto eval = evaluate_time_range(tr, time, date);

                if (eval.matches) {
                    result.state = rule.state;
                    result.rule_index = rule_idx;

                    if (rule.comment) {
                        result.comment = rule.comment;
                    }
                }

                if (eval.next_change && (!next_change || *eval.next_change < *next_change)) {
                    next_change = eval.next_change;
                }
            }
        }
    }

    // If no rules matched, default to closed
    if (result.rule_index == -1) {
        // Next change would be when some rule starts matching
        // For simplicity, check start of next day
        auto tomorrow = std::chrono::sys_days{date} + std::chrono::days{1};
        if (!next_change) {
            next_change = tomorrow;
        }
    }

    result.next_change = next_change;
    return result;
}

std::string Evaluator::get_state_string(TimePoint time, bool past_tense) const {
    auto result = get_state(time);
    switch (result.state) {
        case State::Open: return "open";
        case State::Unknown: return "unknown";
        default: return past_tense ? "closed" : "close";
    }
}

bool Evaluator::is_open(TimePoint time) const {
    return get_state(time).state == State::Open;
}

bool Evaluator::is_unknown(TimePoint time) const {
    return get_state(time).state == State::Unknown;
}

std::optional<std::string> Evaluator::get_comment(TimePoint time) const {
    return get_state(time).comment;
}

std::optional<TimePoint> Evaluator::get_next_change(TimePoint time, TimePoint max_time) const {
    if (max_time == TimePoint{}) {
        max_time = time + kFiveYears;
    }

    auto current = get_state(time);
    auto current_state = current.state;
    auto iter_time = time;

    while (iter_time < max_time) {
        auto result = get_state(iter_time);

        if (result.state != current_state) {
            return iter_time;
        }

        if (result.next_change && *result.next_change > iter_time) {
            iter_time = *result.next_change;
        } else {
            // Advance by a small amount to avoid infinite loop
            iter_time += std::chrono::minutes{1};
        }
    }

    return std::nullopt;
}

std::vector<OpenInterval> Evaluator::get_open_intervals(TimePoint from, TimePoint to) const {
    std::vector<OpenInterval> result;

    auto current = get_state(from);
    auto iter_time = from;

    while (iter_time < to) {
        auto state = get_state(iter_time);

        if (state.state == State::Open || state.state == State::Unknown) {
            OpenInterval interval;
            interval.start = iter_time;
            interval.state = state.state;
            interval.comment = state.comment;

            // Find end of this interval
            auto next = get_next_change(iter_time, to);
            interval.end = next.value_or(to);

            result.push_back(interval);
            iter_time = interval.end;
        } else if (state.next_change && *state.next_change > iter_time) {
            iter_time = *state.next_change;
        } else {
            iter_time += std::chrono::minutes{1};
        }
    }

    return result;
}

std::pair<int64_t, int64_t> Evaluator::get_open_duration(TimePoint from, TimePoint to) const {
    int64_t open_ms = 0;
    int64_t unknown_ms = 0;

    auto intervals = get_open_intervals(from, to);
    for (const auto& interval : intervals) {
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            interval.end - interval.start
        ).count();

        if (interval.state == State::Open) {
            open_ms += duration;
        } else if (interval.state == State::Unknown) {
            unknown_ms += duration;
        }
    }

    return {open_ms, unknown_ms};
}

int Evaluator::get_matching_rule(TimePoint time) const {
    return get_state(time).rule_index;
}

bool Evaluator::is_week_stable() const {
    return week_stable_;
}

std::string Evaluator::prettify() const {
    // TODO: Implement prettification
    return "";
}

// Selector evaluation implementations

Evaluator::EvalResult Evaluator::evaluate_year_selector(const YearRange& selector, int year) const {
    EvalResult result{false, std::nullopt, std::nullopt};

    if (year < selector.start) {
        // Next change is start of the range
        auto next_year = std::chrono::year{selector.start}/1/1;
        result.next_change = std::chrono::sys_days{next_year};
        return result;
    }

    if (year > selector.end) {
        return result;  // Past the range
    }

    // Check step
    if (selector.step > 1) {
        int offset = year - selector.start;
        if (offset % selector.step != 0) {
            // Find next matching year
            int next = selector.start + ((offset / selector.step) + 1) * selector.step;
            if (next <= selector.end) {
                auto next_year = std::chrono::year{next}/1/1;
                result.next_change = std::chrono::sys_days{next_year};
            }
            return result;
        }
    }

    result.matches = true;

    // Next change is start of next year (or end of range)
    if (year < selector.end) {
        auto next_year = std::chrono::year{year + 1}/1/1;
        result.next_change = std::chrono::sys_days{next_year};
    }

    return result;
}

Evaluator::EvalResult Evaluator::evaluate_date_range(
    const DateRange& selector,
    std::chrono::year_month_day date
) const {
    EvalResult result{false, std::nullopt, std::nullopt};

    int year = static_cast<int>(date.year());
    int month = static_cast<unsigned>(date.month()) - 1;  // 0-based
    int day = static_cast<unsigned>(date.day());

    switch (selector.type) {
        case DateRange::Type::MonthRange: {
            auto mr = std::get<MonthRange>(selector.value);

            if (mr.start <= mr.end) {
                result.matches = (month >= mr.start && month <= mr.end);
            } else {
                // Wraps year (e.g., Nov-Feb)
                result.matches = (month >= mr.start || month <= mr.end);
            }

            if (result.matches) {
                // Next change is first day of month after end
                int next_month = (mr.end + 1) % 12;
                int next_year = year + (next_month == 0 ? 1 : 0);
                auto next = std::chrono::year{next_year}/std::chrono::month{static_cast<unsigned>(next_month + 1)}/1;
                result.next_change = std::chrono::sys_days{next};
            } else {
                // Next change is first day of start month
                int next_year = (month > mr.start) ? year + 1 : year;
                auto next = std::chrono::year{next_year}/std::chrono::month{static_cast<unsigned>(mr.start + 1)}/1;
                result.next_change = std::chrono::sys_days{next};
            }
            break;
        }

        case DateRange::Type::MonthDayRange: {
            auto [start_md, end_md] = std::get<std::pair<MonthDay, MonthDay>>(selector.value);

            int start_num = start_md.month * 100 + start_md.day;
            int end_num = end_md.month * 100 + end_md.day;
            int cur_num = month * 100 + day;

            if (start_num <= end_num) {
                result.matches = (cur_num >= start_num && cur_num <= end_num);
            } else {
                result.matches = (cur_num >= start_num || cur_num <= end_num);
            }
            break;
        }

        case DateRange::Type::Easter: {
            int offset = std::get<int8_t>(selector.value);
            auto easter = holidays_->get_public_holidays_for_year(
                location_.country_code, location_.state, year
            );
            // Simplified - would need proper Easter calculation
            (void)offset;
            (void)easter;
            break;
        }

        case DateRange::Type::WeekRange: {
            auto wr = std::get<WeekRange>(selector.value);
            // Calculate week number
            auto sys_days = std::chrono::sys_days{date};
            int day_of_year = static_cast<int>((sys_days - std::chrono::sys_days{date.year()/1/1}).count()) + 1;
            int week = (day_of_year + 6) / 7;

            result.matches = (week >= wr.start && week <= wr.end);
            break;
        }

        case DateRange::Type::MonthDayPlus: {
            // Open-ended date range starting from a specific day
            auto [start_md, end_md] = std::get<std::pair<MonthDay, MonthDay>>(selector.value);
            int start_num = start_md.month * 100 + start_md.day;
            int cur_num = month * 100 + day;
            result.matches = (cur_num >= start_num);
            break;
        }

        case DateRange::Type::NthWeekday: {
            // E.g., Nov Th[4] (4th Thursday of November)
            auto nw = std::get<NthWeekday>(selector.value);

            if (month != nw.month) {
                result.matches = false;
                break;
            }

            auto sys_days = std::chrono::sys_days{date};
            auto weekday = std::chrono::weekday{sys_days};
            int wd = weekday.c_encoding();

            if (wd != nw.weekday) {
                result.matches = false;
                break;
            }

            unsigned day_num = static_cast<unsigned>(date.day());
            int nth_occurrence = (day_num - 1) / 7 + 1;

            if (nw.nth > 0) {
                result.matches = (nth_occurrence == nw.nth);
            } else {
                // Negative nth - count from end
                auto last_day = std::chrono::year_month_day_last{
                    date.year(), std::chrono::month_day_last{date.month()}
                };
                int days_from_end = static_cast<unsigned>(last_day.day()) - day_num;
                int nth_from_end = -(days_from_end / 7 + 1);
                result.matches = (nth_from_end == nw.nth);
            }

            // Apply day offset
            if (result.matches && nw.day_offset != 0) {
                // Day offset means we need to check the offset date, not today
                // This is simplified - actual logic would need date arithmetic
                result.matches = false;  // Reset, check offset date
                auto target = sys_days + std::chrono::days{nw.day_offset};
                auto target_ymd = std::chrono::year_month_day{target};
                if (target_ymd == date) {
                    result.matches = true;
                }
            }
            break;
        }

        case DateRange::Type::NthWeekdayRange: {
            // E.g., Mar Su[-1]-Oct Su[-1] (last Sunday of March to last Sunday of October)
            auto nwr = std::get<NthWeekdayRange>(selector.value);

            // Calculate start date (nth weekday of start month)
            auto start_date = calculate_nth_weekday(
                year, nwr.start_month, nwr.start_weekday, nwr.start_nth
            );
            if (start_date) {
                start_date = std::chrono::sys_days{*start_date} +
                             std::chrono::days{nwr.start_day_offset};
            }

            // Calculate end date
            auto end_date = calculate_nth_weekday(
                year, nwr.end_month, nwr.end_weekday, nwr.end_nth
            );
            if (end_date) {
                end_date = std::chrono::sys_days{*end_date} +
                           std::chrono::days{nwr.end_day_offset};
            }

            if (start_date && end_date) {
                auto sys_days = std::chrono::sys_days{date};
                auto start_sys = std::chrono::sys_days{*start_date};
                auto end_sys = std::chrono::sys_days{*end_date};

                if (start_sys <= end_sys) {
                    result.matches = (sys_days >= start_sys && sys_days <= end_sys);
                } else {
                    // Wraps year boundary
                    result.matches = (sys_days >= start_sys || sys_days <= end_sys);
                }
            }
            break;
        }
    }

    return result;
}

Evaluator::EvalResult Evaluator::evaluate_weekday_selector(
    const WeekdayRange& selector,
    std::chrono::year_month_day date
) const {
    EvalResult result{false, std::nullopt, std::nullopt};

    auto sys_days = std::chrono::sys_days{date};
    auto weekday = std::chrono::weekday{sys_days};
    int wd = weekday.c_encoding();  // 0=Su, 1=Mo, ..., 6=Sa

    // Handle constraints (e.g., Mo[1] for first Monday)
    if (!selector.constraints.empty()) {
        for (const auto& constraint : selector.constraints) {
            if (constraint.weekday != wd) continue;

            // Check nth occurrence
            unsigned day_num = static_cast<unsigned>(date.day());
            int nth_occurrence = (day_num - 1) / 7 + 1;

            // Also calculate from end of month
            auto last_day = std::chrono::year_month_day_last{
                date.year(), std::chrono::month_day_last{date.month()}
            };
            int days_from_end = static_cast<unsigned>(last_day.day()) - day_num;
            int nth_from_end = -(days_from_end / 7 + 1);

            for (int8_t n : constraint.nth) {
                if (n > 0 && n == nth_occurrence) {
                    result.matches = true;
                    break;
                }
                if (n < 0 && n == nth_from_end) {
                    result.matches = true;
                    break;
                }
            }
        }
    } else {
        // Simple weekday range
        if (selector.start <= selector.end) {
            result.matches = (wd >= selector.start && wd <= selector.end);
        } else {
            // Wraps week (e.g., Fr-Mo)
            result.matches = (wd >= selector.start || wd <= selector.end);
        }
    }

    // Calculate next change
    if (result.matches) {
        // Next change is midnight of next day outside range
        int next_wd = (selector.end + 1) % 7;
        int days_until = (next_wd - wd + 7) % 7;
        if (days_until == 0) days_until = 7;
        result.next_change = sys_days + std::chrono::days{days_until};
    } else {
        // Next change is start of range
        int days_until = (selector.start - wd + 7) % 7;
        if (days_until == 0) days_until = 7;
        result.next_change = sys_days + std::chrono::days{days_until};
    }

    return result;
}

Evaluator::EvalResult Evaluator::evaluate_holiday_selector(
    const HolidaySelector& selector,
    std::chrono::year_month_day date
) const {
    EvalResult result{false, std::nullopt, std::nullopt};

    if (selector.type == HolidaySelector::Type::PublicHoliday) {
        // Check if date + offset is a public holiday
        auto check_date = std::chrono::sys_days{date} + std::chrono::days{-selector.offset_days};
        auto check_ymd = std::chrono::year_month_day{check_date};

        auto holiday_name = holidays_->is_public_holiday(
            location_.country_code, location_.state, check_ymd
        );

        if (holiday_name) {
            result.matches = true;
            if (selector.offset_days > 0) {
                result.comment = "Day after " + *holiday_name;
            } else if (selector.offset_days < 0) {
                result.comment = "Day before " + *holiday_name;
            } else {
                result.comment = *holiday_name;
            }
        }
    } else {
        // School holiday
        result.matches = holidays_->is_school_holiday(
            location_.country_code, location_.state, date
        );
    }

    return result;
}

Evaluator::EvalResult Evaluator::evaluate_time_range(
    const TimeRange& selector,
    TimePoint time,
    std::chrono::year_month_day date
) const {
    EvalResult result{false, std::nullopt, std::nullopt};

    int current_mins = minutes_from_midnight(time);
    int start_mins = resolve_time_value(selector.start, date);
    int end_mins = resolve_time_value(selector.end, date);

    // Handle open-end
    if (selector.start.open_end) {
        if (current_mins >= start_mins) {
            result.matches = true;
            // Guess closing time (e.g., 3 hours later, max midnight)
            int guessed_end = std::min(start_mins + 180, kMinutesInDay);
            result.next_change = from_date_minutes(date, guessed_end);
        } else {
            result.next_change = from_date_minutes(date, start_mins);
        }
        return result;
    }

    // Normal range
    if (!selector.wraps_midnight) {
        if (current_mins >= start_mins && current_mins < end_mins) {
            result.matches = true;
            result.next_change = from_date_minutes(date, end_mins);
        } else if (current_mins < start_mins) {
            result.next_change = from_date_minutes(date, start_mins);
        } else {
            // Past end, next is tomorrow's start
            auto tomorrow = std::chrono::sys_days{date} + std::chrono::days{1};
            result.next_change = std::chrono::sys_days{tomorrow} + std::chrono::minutes{start_mins};
        }
    } else {
        // Wraps midnight (e.g., 22:00-02:00)
        if (current_mins >= start_mins || current_mins < end_mins) {
            result.matches = true;
            if (current_mins >= start_mins) {
                // After start, next change is end tomorrow
                auto tomorrow = std::chrono::sys_days{date} + std::chrono::days{1};
                result.next_change = std::chrono::sys_days{tomorrow} + std::chrono::minutes{end_mins};
            } else {
                result.next_change = from_date_minutes(date, end_mins);
            }
        } else {
            result.next_change = from_date_minutes(date, start_mins);
        }
    }

    return result;
}

int16_t Evaluator::resolve_time_value(const TimeValue& tv, std::chrono::year_month_day date) const {
    if (tv.type == TimeValue::Type::Fixed) {
        return tv.minutes;
    }

    // Get sun times
    int tz_offset = 0;  // TODO: Parse timezone from location
    return SunCalc::get_event_minutes(date, location_.latitude, location_.longitude, tv.type, tz_offset)
           + tv.minutes;  // Add any offset
}

std::chrono::year_month_day Evaluator::to_date(TimePoint tp) {
    auto dp = std::chrono::floor<std::chrono::days>(tp);
    return std::chrono::year_month_day{dp};
}

int16_t Evaluator::minutes_from_midnight(TimePoint tp) {
    auto dp = std::chrono::floor<std::chrono::days>(tp);
    auto time_since_midnight = tp - dp;
    return static_cast<int16_t>(
        std::chrono::duration_cast<std::chrono::minutes>(time_since_midnight).count()
    );
}

TimePoint Evaluator::from_date_minutes(std::chrono::year_month_day date, int16_t minutes) {
    auto sys_days = std::chrono::sys_days{date};
    return sys_days + std::chrono::minutes{minutes};
}

std::optional<std::chrono::year_month_day> Evaluator::calculate_nth_weekday(
    int year, int month, int weekday, int nth
) {
    // Calculate the nth occurrence of a weekday in a month
    // weekday: 0=Su, 1=Mo, ..., 6=Sa
    // nth: 1-5 for first to fifth, or -1 to -5 for last to fifth-to-last

    auto ym = std::chrono::year{year}/std::chrono::month{static_cast<unsigned>(month + 1)};

    if (nth > 0) {
        // Find first occurrence of weekday, then add (nth-1) weeks
        auto first = std::chrono::sys_days{ym/1};
        auto first_wd = std::chrono::weekday{first}.c_encoding();

        int days_to_add = (weekday - first_wd + 7) % 7;
        auto first_occurrence = first + std::chrono::days{days_to_add};

        auto target = first_occurrence + std::chrono::days{(nth - 1) * 7};
        auto target_ymd = std::chrono::year_month_day{target};

        // Check it's still in the same month
        if (static_cast<unsigned>(target_ymd.month()) == static_cast<unsigned>(month + 1)) {
            return target_ymd;
        }
        return std::nullopt;
    } else {
        // Negative nth - count from end of month
        auto last_day = std::chrono::year_month_day_last{
            std::chrono::year{year},
            std::chrono::month_day_last{std::chrono::month{static_cast<unsigned>(month + 1)}}
        };
        auto last = std::chrono::sys_days{last_day};
        auto last_wd = std::chrono::weekday{last}.c_encoding();

        int days_to_sub = (last_wd - weekday + 7) % 7;
        auto last_occurrence = last - std::chrono::days{days_to_sub};

        auto target = last_occurrence - std::chrono::days{(-nth - 1) * 7};
        auto target_ymd = std::chrono::year_month_day{target};

        // Check it's still in the same month
        if (static_cast<unsigned>(target_ymd.month()) == static_cast<unsigned>(month + 1)) {
            return target_ymd;
        }
        return std::nullopt;
    }
}

}  // namespace opening_hours
