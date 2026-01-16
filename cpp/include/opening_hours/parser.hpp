// State machine parser for opening_hours
#pragma once

#include "tokenizer.hpp"
#include "types.hpp"

namespace opening_hours {

// Parser state machine states
enum class ParserState : uint8_t {
    Start,              // Initial state, expecting rule start
    InYearSelector,     // Parsing year range
    InMonthSelector,    // Parsing month/monthday range
    InWeekSelector,     // Parsing week range
    InWeekdaySelector,  // Parsing weekday range
    InHolidaySelector,  // Parsing PH/SH
    InTimeSelector,     // Parsing time range
    InState,            // Parsing state keyword
    InComment,          // Parsing comment
    RuleSeparator,      // Expecting ; or ,
    Error,              // Parse error
    Done                // Finished parsing
};

// Parser for opening_hours strings
// Uses a state machine for single-pass parsing
class Parser {
public:
    struct Result {
        std::vector<Rule> rules;
        std::vector<ParseWarning> warnings;
        bool success = false;
    };

    explicit Parser(std::string_view input, const Config& config = {});

    // Parse the input string
    [[nodiscard]] Result parse();

private:
    Tokenizer tokenizer_;
    Config config_;
    std::vector<Token> tokens_;
    size_t token_pos_ = 0;
    ParserState state_ = ParserState::Start;

    std::vector<Rule> rules_;
    std::vector<ParseWarning> warnings_;
    Rule current_rule_;

    // Current and peek token access
    [[nodiscard]] const Token& current() const;
    [[nodiscard]] const Token& peek(size_t offset = 1) const;
    void advance();
    [[nodiscard]] bool at_end() const;

    // Match helpers
    [[nodiscard]] bool match(TokenType type);
    [[nodiscard]] bool match_any(std::initializer_list<TokenType> types);
    void expect(TokenType type, std::string_view error_msg);

    // State machine transitions
    void process_start();
    void process_year_selector();
    void process_month_selector();
    void process_week_selector();
    void process_weekday_selector();
    void process_holiday_selector();
    void process_time_selector();
    void process_state();
    void process_comment();
    void process_rule_separator();

    // Selector parsing helpers
    [[nodiscard]] std::optional<YearRange> parse_year_range();
    [[nodiscard]] std::optional<DateRange> parse_month_range();
    [[nodiscard]] std::optional<DateRange> parse_monthday_range();
    [[nodiscard]] std::optional<int8_t> parse_week_number();
    [[nodiscard]] std::optional<WeekdayRange> parse_weekday_range();
    [[nodiscard]] std::optional<HolidaySelector> parse_holiday();
    [[nodiscard]] std::optional<TimeRange> parse_time_range();
    [[nodiscard]] std::optional<TimeValue> parse_time_value();
    [[nodiscard]] int16_t parse_time_offset();  // For (sunrise+01:00)

    // Rule finalization
    void finalize_rule();
    void create_wrapped_rule();  // For times crossing midnight

    // Error handling
    void error(std::string_view message);
    void warn(std::string_view message);

    // Determine what selector type the current token starts
    [[nodiscard]] ParserState determine_selector_type() const;
};

}  // namespace opening_hours
