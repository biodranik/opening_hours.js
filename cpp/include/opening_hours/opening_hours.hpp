// Main public API for opening_hours C++ library
#pragma once

#include "evaluator.hpp"
#include "holidays.hpp"
#include "parser.hpp"
#include "sun_calc.hpp"
#include "tokenizer.hpp"
#include "types.hpp"

#include <memory>
#include <stdexcept>

namespace opening_hours {

// Exception for parsing errors
class ParseError : public std::runtime_error {
public:
    ParseError(std::string message, size_t position, int rule_index = -1)
        : std::runtime_error(std::move(message))
        , position_(position)
        , rule_index_(rule_index) {}

    [[nodiscard]] size_t position() const { return position_; }
    [[nodiscard]] int rule_index() const { return rule_index_; }

private:
    size_t position_;
    int rule_index_;
};

// Main opening_hours class - the primary public API
class OpeningHours {
public:
    // Construct from an opening_hours string
    // Throws ParseError if parsing fails
    explicit OpeningHours(
        std::string_view value,
        const Location& location = {},
        const Config& config = {}
    );

    // Parse without throwing (returns optional)
    [[nodiscard]] static std::optional<OpeningHours> try_parse(
        std::string_view value,
        const Location& location = {},
        const Config& config = {}
    );

    // Copy and move
    OpeningHours(const OpeningHours&);
    OpeningHours& operator=(const OpeningHours&);
    OpeningHours(OpeningHours&&) noexcept;
    OpeningHours& operator=(OpeningHours&&) noexcept;
    ~OpeningHours();

    // Simple API - check state at a time (defaults to now)
    [[nodiscard]] bool is_open(TimePoint time = Clock::now()) const;
    [[nodiscard]] bool is_unknown(TimePoint time = Clock::now()) const;
    [[nodiscard]] State get_state(TimePoint time = Clock::now()) const;
    [[nodiscard]] std::string get_state_string(
        TimePoint time = Clock::now(),
        bool past_tense = false
    ) const;
    [[nodiscard]] std::optional<std::string> get_comment(
        TimePoint time = Clock::now()
    ) const;
    [[nodiscard]] int get_matching_rule(TimePoint time = Clock::now()) const;

    // Time-based queries
    [[nodiscard]] std::optional<TimePoint> get_next_change(
        TimePoint time = Clock::now(),
        std::optional<TimePoint> max_time = std::nullopt
    ) const;

    [[nodiscard]] std::vector<OpenInterval> get_open_intervals(
        TimePoint from,
        TimePoint to
    ) const;

    [[nodiscard]] std::pair<int64_t, int64_t> get_open_duration(
        TimePoint from,
        TimePoint to
    ) const;

    // Utilities
    [[nodiscard]] std::vector<ParseWarning> get_warnings() const;
    [[nodiscard]] std::string prettify() const;
    [[nodiscard]] bool is_week_stable() const;
    [[nodiscard]] bool is_equal_to(
        const OpeningHours& other,
        TimePoint start = Clock::now()
    ) const;

    // Iterator for traversing state changes
    class Iterator {
    public:
        Iterator(const OpeningHours& oh, TimePoint start);

        [[nodiscard]] TimePoint date() const { return current_time_; }
        [[nodiscard]] State state() const { return current_state_.state; }
        [[nodiscard]] bool is_open() const { return current_state_.state == State::Open; }
        [[nodiscard]] bool is_unknown() const { return current_state_.state == State::Unknown; }
        [[nodiscard]] std::optional<std::string> comment() const { return current_state_.comment; }
        [[nodiscard]] int matching_rule() const { return current_state_.rule_index; }

        // Advance to next state change, returns false if past limit
        bool advance(std::optional<TimePoint> limit = std::nullopt);

        void set_date(TimePoint time);

    private:
        const OpeningHours* oh_;
        TimePoint current_time_;
        StateResult current_state_;
        StateResult prev_state_;
    };

    [[nodiscard]] Iterator get_iterator(TimePoint start = Clock::now()) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Convenience function for simple use
[[nodiscard]] inline bool is_open(
    std::string_view value,
    TimePoint time = Clock::now(),
    const Location& location = {}
) {
    return OpeningHours(value, location).is_open(time);
}

// Initialize the library (loads holiday data)
void initialize(const std::filesystem::path& holiday_data_dir = {});

}  // namespace opening_hours
