#include "opening_hours/parser.hpp"

namespace opening_hours {

namespace {

constexpr int kMinutesInDay = 24 * 60;

// Sentinel token for out-of-bounds access
const Token kEndToken{TokenType::End, 0, 0};

}  // namespace

Parser::Parser(std::string_view input, const Config& config)
    : tokenizer_(input), config_(config) {}

Parser::Result Parser::parse() {
    Result result;

    // Tokenize first
    tokens_ = tokenizer_.tokenize();
    warnings_ = tokenizer_.warnings();
    token_pos_ = 0;

    // Handle empty input - this is valid, just means no rules
    if (tokens_.empty() || (tokens_.size() == 1 && tokens_[0].type == TokenType::End)) {
        result.success = true;
        return result;
    }

    // State machine parsing
    state_ = ParserState::Start;
    current_rule_ = Rule{};

    while (state_ != ParserState::Done && state_ != ParserState::Error) {
        switch (state_) {
            case ParserState::Start:
                process_start();
                break;
            case ParserState::InYearSelector:
                process_year_selector();
                break;
            case ParserState::InMonthSelector:
                process_month_selector();
                break;
            case ParserState::InWeekSelector:
                process_week_selector();
                break;
            case ParserState::InWeekdaySelector:
                process_weekday_selector();
                break;
            case ParserState::InHolidaySelector:
                process_holiday_selector();
                break;
            case ParserState::InTimeSelector:
                process_time_selector();
                break;
            case ParserState::InState:
                process_state();
                break;
            case ParserState::InComment:
                process_comment();
                break;
            case ParserState::RuleSeparator:
                process_rule_separator();
                break;
            default:
                break;
        }
    }

    // Finalize last rule if any
    if (state_ != ParserState::Error) {
        finalize_rule();
    }

    result.rules = std::move(rules_);
    result.warnings = std::move(warnings_);
    result.success = (state_ != ParserState::Error);
    return result;
}

const Token& Parser::current() const {
    return token_pos_ < tokens_.size() ? tokens_[token_pos_] : kEndToken;
}

const Token& Parser::peek(size_t offset) const {
    size_t idx = token_pos_ + offset;
    return idx < tokens_.size() ? tokens_[idx] : kEndToken;
}

void Parser::advance() {
    if (token_pos_ < tokens_.size()) {
        ++token_pos_;
    }
}

bool Parser::at_end() const {
    return current().type == TokenType::End;
}

bool Parser::match(TokenType type) {
    if (current().type == type) {
        advance();
        return true;
    }
    return false;
}

bool Parser::match_any(std::initializer_list<TokenType> types) {
    for (auto t : types) {
        if (current().type == t) {
            advance();
            return true;
        }
    }
    return false;
}

void Parser::expect(TokenType type, std::string_view error_msg) {
    if (!match(type)) {
        error(error_msg);
    }
}

void Parser::process_start() {
    if (at_end()) {
        state_ = ParserState::Done;
        return;
    }

    // Check for 24/7
    if (match(TokenType::TwentyFourSeven)) {
        current_rule_.state = State::Open;
        // Add a full 24-hour time range (00:00-24:00)
        TimeRange full_day;
        full_day.start = TimeValue{TimeValue::Type::Fixed, 0, 0};
        full_day.end = TimeValue{TimeValue::Type::Fixed, 24 * 60, 0};
        current_rule_.times.push_back(full_day);
        state_ = ParserState::RuleSeparator;
        return;
    }

    // Determine what type of selector this is
    state_ = determine_selector_type();
}

ParserState Parser::determine_selector_type() const {
    const auto& tok = current();

    switch (tok.type) {
        case TokenType::Year:
            return ParserState::InYearSelector;

        case TokenType::Month:
            // Could be month range or month-day
            return ParserState::InMonthSelector;

        case TokenType::Week:
            return ParserState::InWeekSelector;

        case TokenType::Weekday:
            return ParserState::InWeekdaySelector;

        case TokenType::Holiday:
        case TokenType::Event:
            return ParserState::InHolidaySelector;

        case TokenType::Number:
            // Could be time (10:00) or year or week number
            if (peek().type == TokenType::TimeSep) {
                return ParserState::InTimeSelector;
            }
            // 4-digit number starting with 19 or 20 is likely year
            if (tok.as_int() >= 1900 && tok.as_int() <= 2100) {
                return ParserState::InYearSelector;
            }
            return ParserState::InTimeSelector;

        case TokenType::TimeVar:
            return ParserState::InTimeSelector;

        case TokenType::StateKeyword:
            return ParserState::InState;

        case TokenType::Comment:
            return ParserState::InComment;

        case TokenType::OpenParen:
            // Variable time with calculation: (sunrise+01:00)
            return ParserState::InTimeSelector;

        case TokenType::RuleSep:
        case TokenType::FallbackSep:
        case TokenType::ListSep:
            return ParserState::RuleSeparator;

        case TokenType::End:
            return ParserState::Done;

        case TokenType::Invalid:
        default:
            return ParserState::Error;
    }
}

void Parser::process_year_selector() {
    auto year_range = parse_year_range();
    if (year_range) {
        current_rule_.years.push_back(*year_range);

        // Check for more years separated by comma
        while (match(TokenType::ListSep)) {
            auto next = parse_year_range();
            if (next) {
                current_rule_.years.push_back(*next);
            }
        }
    }

    // After year, could be colon separator then other selectors
    (void)match_any({TokenType::Colon, TokenType::TimeSep});  // Optional separator for readability

    state_ = determine_selector_type();
}

std::optional<YearRange> Parser::parse_year_range() {
    if (!current().is_any_of({TokenType::Year, TokenType::Number})) {
        return std::nullopt;
    }

    YearRange range;
    range.start = static_cast<int16_t>(current().as_int());
    range.end = range.start;
    advance();

    // Check for open-ended range (2060+)
    if (match(TokenType::Plus)) {
        range.end = 9999;  // Open-ended
        return range;
    }

    // Check for range
    if (match(TokenType::RangeSep)) {
        if (current().is_any_of({TokenType::Year, TokenType::Number})) {
            range.end = static_cast<int16_t>(current().as_int());
            advance();
        }

        // Check for step
        if (match(TokenType::Slash)) {
            if (current().type == TokenType::Number) {
                range.step = static_cast<int8_t>(current().as_int());
                advance();
            }
        }
    }

    return range;
}

void Parser::process_month_selector() {
    auto range = parse_month_range();
    if (range) {
        current_rule_.dates.push_back(*range);

        // Check for more ranges
        while (match(TokenType::ListSep)) {
            auto next = parse_month_range();
            if (next) {
                current_rule_.dates.push_back(*next);
            } else {
                // Might be switching to different selector type
                break;
            }
        }
    }

    (void)match_any({TokenType::Colon, TokenType::TimeSep});  // Optional separator for readability
    state_ = determine_selector_type();
}

std::optional<DateRange> Parser::parse_month_range() {
    if (current().type != TokenType::Month) {
        return std::nullopt;
    }

    DateRange range;
    int8_t start_month = static_cast<int8_t>(current().as_int());
    advance();

    // Check if followed by weekday (Mar Su[-1] pattern - n-th weekday in month)
    if (current().type == TokenType::Weekday) {
        int8_t weekday = static_cast<int8_t>(current().as_int());
        advance();

        int8_t nth = 0;
        // Check for [n] constraint
        if (match(TokenType::OpenBracket)) {
            bool negative = match(TokenType::RangeSep);
            if (current().type == TokenType::Number) {
                nth = static_cast<int8_t>(current().as_int());
                if (negative) nth = -nth;
                advance();
            }
            (void)match(TokenType::CloseBracket);  // Expect but continue if missing
        }

        // Check for day offset like "+1 day" or "-1 day"
        int8_t day_offset = 0;
        if (match(TokenType::Plus)) {
            if (current().type == TokenType::Number) {
                day_offset = static_cast<int8_t>(current().as_int());
                advance();
                (void)match(TokenType::CalcDay);
            }
        } else if (current().type == TokenType::RangeSep && peek().type == TokenType::Number) {
            advance();  // skip -
            day_offset = -static_cast<int8_t>(current().as_int());
            advance();
            (void)match(TokenType::CalcDay);
        }

        // Check for range to another month's nth weekday (Mar Su[-1]-Oct Su[-1])
        if (match(TokenType::RangeSep)) {
            if (current().type == TokenType::Month) {
                int8_t end_month = static_cast<int8_t>(current().as_int());
                advance();

                int8_t end_weekday = weekday;  // Default same weekday
                int8_t end_nth = nth;

                if (current().type == TokenType::Weekday) {
                    end_weekday = static_cast<int8_t>(current().as_int());
                    advance();

                    if (match(TokenType::OpenBracket)) {
                        bool end_negative = match(TokenType::RangeSep);
                        if (current().type == TokenType::Number) {
                            end_nth = static_cast<int8_t>(current().as_int());
                            if (end_negative) end_nth = -end_nth;
                            advance();
                        }
                        (void)match(TokenType::CloseBracket);
                    }
                }

                // Check for day offset on end
                int8_t end_day_offset = 0;
                if (match(TokenType::Plus)) {
                    if (current().type == TokenType::Number) {
                        end_day_offset = static_cast<int8_t>(current().as_int());
                        advance();
                        (void)match(TokenType::CalcDay);
                    }
                } else if (current().type == TokenType::RangeSep && peek().type == TokenType::Number) {
                    advance();
                    end_day_offset = -static_cast<int8_t>(current().as_int());
                    advance();
                    (void)match(TokenType::CalcDay);
                }

                range.type = DateRange::Type::NthWeekdayRange;
                range.value = NthWeekdayRange{
                    start_month, weekday, nth, day_offset,
                    end_month, end_weekday, end_nth, end_day_offset
                };
                return range;
            }
        }

        // Single nth weekday in month
        range.type = DateRange::Type::NthWeekday;
        range.value = NthWeekday{start_month, weekday, nth, day_offset};
        return range;
    }

    // Check if followed by day number (month-day range)
    // But NOT if followed by time (number:number pattern like "08:00")
    if (current().type == TokenType::Number && peek().type != TokenType::TimeSep) {
        range.type = DateRange::Type::MonthDayRange;
        int8_t start_day = static_cast<int8_t>(current().as_int());
        advance();

        MonthDay start{start_month, start_day};
        MonthDay end = start;

        // Check for range
        if (match(TokenType::RangeSep)) {
            if (current().type == TokenType::Month) {
                end.month = static_cast<int8_t>(current().as_int());
                advance();
                if (current().type == TokenType::Number && peek().type != TokenType::TimeSep) {
                    end.day = static_cast<int8_t>(current().as_int());
                    advance();
                }
            } else if (current().type == TokenType::Number && peek().type != TokenType::TimeSep) {
                // Same month, different day (Jan 23-25)
                end.day = static_cast<int8_t>(current().as_int());
                advance();
            }
        }

        // Check for step (e.g., /2 for every 2nd day)
        if (match(TokenType::Slash)) {
            if (current().type == TokenType::Number) {
                range.step = static_cast<int8_t>(current().as_int());
                advance();
            }
        }

        // Check for open-ended (+)
        if (match(TokenType::Plus)) {
            range.type = DateRange::Type::MonthDayPlus;
        }

        range.value = std::make_pair(start, end);
        return range;
    }

    range.type = DateRange::Type::MonthRange;
    int8_t end_month = start_month;

    // Check for range
    if (match(TokenType::RangeSep)) {
        if (current().type == TokenType::Month) {
            end_month = static_cast<int8_t>(current().as_int());
            advance();
        }
    }

    range.value = MonthRange{start_month, end_month};
    return range;
}

void Parser::process_week_selector() {
    expect(TokenType::Week, "Expected 'week' keyword");

    // Parse week numbers
    do {
        if (auto week = parse_week_number()) {
            current_rule_.weeks.push_back(*week);
        }
    } while (match(TokenType::ListSep));

    (void)match_any({TokenType::Colon, TokenType::TimeSep});  // Optional separator for readability
    state_ = determine_selector_type();
}

std::optional<int8_t> Parser::parse_week_number() {
    if (current().type != TokenType::Number) {
        return std::nullopt;
    }

    int8_t start = static_cast<int8_t>(current().as_int());
    advance();

    // Check for range
    if (match(TokenType::RangeSep)) {
        if (current().type == TokenType::Number) {
            int8_t end = static_cast<int8_t>(current().as_int());
            advance();

            // Check for step (e.g., week 01-53/2 for odd weeks)
            int8_t step = 1;
            if (match(TokenType::Slash)) {
                if (current().type == TokenType::Number) {
                    step = static_cast<int8_t>(current().as_int());
                    advance();
                }
            }

            // Add weeks in range with step
            for (int8_t w = start; w <= end; w += step) {
                current_rule_.weeks.push_back(w);
            }
            return std::nullopt;  // Already added
        }
    }

    return start;
}

void Parser::process_weekday_selector() {
    auto range = parse_weekday_range();
    if (range) {
        current_rule_.weekdays.push_back(*range);

        // Check for more weekdays
        while (match(TokenType::ListSep)) {
            if (current().type == TokenType::Weekday) {
                auto next = parse_weekday_range();
                if (next) {
                    current_rule_.weekdays.push_back(*next);
                }
            } else {
                break;
            }
        }
    }

    state_ = determine_selector_type();
}

std::optional<WeekdayRange> Parser::parse_weekday_range() {
    if (current().type != TokenType::Weekday) {
        return std::nullopt;
    }

    WeekdayRange range;
    range.start = static_cast<int8_t>(current().as_int());
    range.end = range.start;
    advance();

    // Check for constraints [1,3,-1]
    if (match(TokenType::OpenBracket)) {
        WeekdayConstraint constraint;
        constraint.weekday = range.start;

        do {
            bool negative = match(TokenType::RangeSep);
            if (current().type == TokenType::Number) {
                int8_t n = static_cast<int8_t>(current().as_int());
                if (negative) n = -n;
                constraint.nth.push_back(n);
                advance();
            }
        } while (match(TokenType::ListSep));

        expect(TokenType::CloseBracket, "Expected ']'");
        range.constraints.push_back(constraint);
        return range;
    }

    // Check for range (Mo-Fr)
    if (match(TokenType::RangeSep)) {
        if (current().type == TokenType::Weekday) {
            range.end = static_cast<int8_t>(current().as_int());
            advance();
        }
    }

    return range;
}

void Parser::process_holiday_selector() {
    auto holiday = parse_holiday();
    if (holiday) {
        current_rule_.holidays.push_back(*holiday);

        // Check for more holidays
        while (match(TokenType::ListSep)) {
            if (current().type == TokenType::Holiday) {
                auto next = parse_holiday();
                if (next) {
                    current_rule_.holidays.push_back(*next);
                }
            } else {
                break;
            }
        }
    }

    state_ = determine_selector_type();
}

std::optional<HolidaySelector> Parser::parse_holiday() {
    if (current().type == TokenType::Event) {
        // Easter
        advance();

        DateRange range;
        range.type = DateRange::Type::Easter;
        int8_t offset = 0;

        // Check for offset
        if (match(TokenType::Plus) || match(TokenType::RangeSep)) {
            bool negative = tokens_[token_pos_ - 1].type == TokenType::RangeSep;
            if (current().type == TokenType::Number) {
                offset = static_cast<int8_t>(current().as_int());
                if (negative) offset = -offset;
                advance();
                (void)match(TokenType::CalcDay);  // Skip "day" or "days"
            }
        }

        range.value = offset;
        current_rule_.dates.push_back(range);
        return std::nullopt;  // Not a holiday selector per se
    }

    if (current().type != TokenType::Holiday) {
        return std::nullopt;
    }

    HolidaySelector selector;
    selector.type = current().as_int() == 0
        ? HolidaySelector::Type::PublicHoliday
        : HolidaySelector::Type::SchoolHoliday;
    advance();

    // Check for offset (PH +1 day)
    if (match(TokenType::Plus)) {
        if (current().type == TokenType::Number) {
            selector.offset_days = static_cast<int8_t>(current().as_int());
            advance();
            (void)match(TokenType::CalcDay);
        }
    } else if (match(TokenType::RangeSep)) {
        if (current().type == TokenType::Number) {
            selector.offset_days = -static_cast<int8_t>(current().as_int());
            advance();
            (void)match(TokenType::CalcDay);
        }
    }

    return selector;
}

void Parser::process_time_selector() {
    auto range = parse_time_range();
    if (range) {
        current_rule_.times.push_back(*range);

        // Check for more time ranges
        while (match(TokenType::ListSep)) {
            if (current().is_any_of({TokenType::Number, TokenType::TimeVar, TokenType::OpenParen})) {
                auto next = parse_time_range();
                if (next) {
                    current_rule_.times.push_back(*next);
                }
            } else {
                break;
            }
        }
    }

    state_ = determine_selector_type();
}

std::optional<TimeRange> Parser::parse_time_range() {
    auto start = parse_time_value();
    if (!start) {
        return std::nullopt;
    }

    TimeRange range;
    range.start = *start;
    range.end = *start;

    // Check for open-end (10:00+)
    if (match(TokenType::Plus)) {
        range.start.open_end = true;
        // Set default end time (midnight + estimated duration)
        range.end = TimeValue::fixed(kMinutesInDay);
        return range;
    }

    // Check for range (10:00-18:00)
    if (match(TokenType::RangeSep)) {
        auto end = parse_time_value();
        if (end) {
            range.end = *end;

            // Check if wraps midnight
            if (range.end.type == TimeValue::Type::Fixed &&
                range.start.type == TimeValue::Type::Fixed &&
                range.end.minutes < range.start.minutes) {
                range.wraps_midnight = true;
            }

            // Check for open-end after range (10:00-18:00+)
            if (match(TokenType::Plus)) {
                range.end.open_end = true;
            }
        }
    }

    return range;
}

std::optional<TimeValue> Parser::parse_time_value() {
    // Variable time with calculation: (sunrise+01:00)
    if (match(TokenType::OpenParen)) {
        if (current().type != TokenType::TimeVar) {
            error("Expected time variable after '('");
            return std::nullopt;
        }

        TimeValue tv;
        switch (current().as_int()) {
            case 0: tv.type = TimeValue::Type::Sunrise; break;
            case 1: tv.type = TimeValue::Type::Sunset; break;
            case 2: tv.type = TimeValue::Type::Dawn; break;
            case 3: tv.type = TimeValue::Type::Dusk; break;
        }
        advance();

        tv.minutes = parse_time_offset();
        expect(TokenType::CloseParen, "Expected ')'");
        return tv;
    }

    // Simple variable time
    if (current().type == TokenType::TimeVar) {
        TimeValue tv;
        switch (current().as_int()) {
            case 0: tv.type = TimeValue::Type::Sunrise; break;
            case 1: tv.type = TimeValue::Type::Sunset; break;
            case 2: tv.type = TimeValue::Type::Dawn; break;
            case 3: tv.type = TimeValue::Type::Dusk; break;
        }
        advance();
        return tv;
    }

    // Fixed time (HH:MM or HH)
    if (current().type == TokenType::Number) {
        int16_t hours = static_cast<int16_t>(current().as_int());
        advance();

        int16_t minutes = 0;
        if (match(TokenType::TimeSep)) {
            if (current().type == TokenType::Number) {
                minutes = static_cast<int16_t>(current().as_int());
                advance();
            }
        }

        return TimeValue::fixed(hours * 60 + minutes);
    }

    return std::nullopt;
}

int16_t Parser::parse_time_offset() {
    int16_t sign = 1;

    if (match(TokenType::Plus)) {
        sign = 1;
    } else if (match(TokenType::RangeSep)) {
        sign = -1;
    } else {
        return 0;
    }

    if (current().type != TokenType::Number) {
        return 0;
    }

    int16_t hours = static_cast<int16_t>(current().as_int());
    advance();

    int16_t minutes = 0;
    if (match(TokenType::TimeSep)) {
        if (current().type == TokenType::Number) {
            minutes = static_cast<int16_t>(current().as_int());
            advance();
        }
    }

    return sign * (hours * 60 + minutes);
}

void Parser::process_state() {
    if (current().type == TokenType::StateKeyword) {
        current_rule_.state = static_cast<State>(current().as_int());
        advance();

        // If state is specified without any time/date selectors, it applies to all times
        // Add a full 24-hour time range
        if (current_rule_.times.empty() && current_rule_.weekdays.empty() &&
            current_rule_.dates.empty() && current_rule_.years.empty() &&
            current_rule_.weeks.empty() && current_rule_.holidays.empty()) {
            TimeRange full_day;
            full_day.start = TimeValue{TimeValue::Type::Fixed, 0, 0};
            full_day.end = TimeValue{TimeValue::Type::Fixed, 24 * 60, 0};
            current_rule_.times.push_back(full_day);
        }
    }

    state_ = determine_selector_type();
}

void Parser::process_comment() {
    if (current().type == TokenType::Comment) {
        current_rule_.comment = std::string(current().as_string());
        advance();
    }

    state_ = determine_selector_type();
}

void Parser::process_rule_separator() {
    bool is_fallback = false;
    bool is_additional = false;

    if (match(TokenType::FallbackSep)) {
        is_fallback = true;
    } else if (match(TokenType::RuleSep)) {
        is_fallback = false;
    } else if (match(TokenType::ListSep)) {
        is_additional = true;
    }

    // Finalize current rule
    finalize_rule();

    // Start new rule
    current_rule_ = Rule{};
    current_rule_.is_fallback = is_fallback;
    current_rule_.is_additional = is_additional;

    if (at_end()) {
        state_ = ParserState::Done;
    } else {
        state_ = ParserState::Start;
    }
}

void Parser::finalize_rule() {
    // Don't add empty rules
    if (current_rule_.times.empty() &&
        current_rule_.weekdays.empty() &&
        current_rule_.dates.empty() &&
        current_rule_.years.empty() &&
        current_rule_.holidays.empty() &&
        current_rule_.weeks.empty() &&
        !current_rule_.comment) {
        return;
    }

    rules_.push_back(std::move(current_rule_));
    current_rule_ = Rule{};
}

void Parser::create_wrapped_rule() {
    // For times crossing midnight, create a shadow rule for the next day
    Rule wrapped = current_rule_;
    wrapped.is_wrapped_rule = true;

    // Shift date selectors by -1 day would be complex
    // For now, just mark the rule as needing special handling
    rules_.push_back(wrapped);
}

void Parser::error(std::string_view message) {
    warnings_.push_back(ParseWarning{
        current().position,
        std::string(message),
        static_cast<int>(rules_.size())
    });
    state_ = ParserState::Error;
}

void Parser::warn(std::string_view message) {
    warnings_.push_back(ParseWarning{
        current().position,
        std::string(message),
        static_cast<int>(rules_.size())
    });
}

}  // namespace opening_hours
