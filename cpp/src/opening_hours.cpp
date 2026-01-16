#include "opening_hours/opening_hours.hpp"

#include "opening_hours/evaluator.hpp"
#include "opening_hours/parser.hpp"

namespace opening_hours {

// Implementation details
struct OpeningHours::Impl {
    std::vector<Rule> rules;
    std::vector<ParseWarning> warnings;
    Location location;
    std::unique_ptr<Evaluator> evaluator;

    Impl(std::vector<Rule> r, std::vector<ParseWarning> w, Location loc)
        : rules(std::move(r))
        , warnings(std::move(w))
        , location(std::move(loc))
        , evaluator(std::make_unique<Evaluator>(rules, location)) {}

    Impl(const Impl& other)
        : rules(other.rules)
        , warnings(other.warnings)
        , location(other.location)
        , evaluator(std::make_unique<Evaluator>(rules, location)) {}
};

OpeningHours::OpeningHours(
    std::string_view value,
    const Location& location,
    const Config& config
) {
    Parser parser(value, config);
    auto result = parser.parse();

    if (!result.success) {
        std::string msg = result.warnings.empty()
            ? "Parse error"
            : result.warnings.front().message;
        size_t pos = result.warnings.empty() ? 0 : result.warnings.front().position;
        throw ParseError(std::move(msg), pos);
    }

    impl_ = std::make_unique<Impl>(
        std::move(result.rules),
        std::move(result.warnings),
        location
    );
}

std::optional<OpeningHours> OpeningHours::try_parse(
    std::string_view value,
    const Location& location,
    const Config& config
) {
    try {
        return OpeningHours(value, location, config);
    } catch (const ParseError&) {
        return std::nullopt;
    }
}

// Copy and move
OpeningHours::OpeningHours(const OpeningHours& other)
    : impl_(other.impl_ ? std::make_unique<Impl>(*other.impl_) : nullptr) {}

OpeningHours& OpeningHours::operator=(const OpeningHours& other) {
    if (this != &other) {
        impl_ = other.impl_ ? std::make_unique<Impl>(*other.impl_) : nullptr;
    }
    return *this;
}

OpeningHours::OpeningHours(OpeningHours&&) noexcept = default;
OpeningHours& OpeningHours::operator=(OpeningHours&&) noexcept = default;
OpeningHours::~OpeningHours() = default;

// Simple API
bool OpeningHours::is_open(TimePoint time) const {
    return impl_->evaluator->is_open(time);
}

bool OpeningHours::is_unknown(TimePoint time) const {
    return impl_->evaluator->is_unknown(time);
}

State OpeningHours::get_state(TimePoint time) const {
    return impl_->evaluator->get_state(time).state;
}

std::string OpeningHours::get_state_string(TimePoint time, bool past_tense) const {
    return impl_->evaluator->get_state_string(time, past_tense);
}

std::optional<std::string> OpeningHours::get_comment(TimePoint time) const {
    return impl_->evaluator->get_comment(time);
}

int OpeningHours::get_matching_rule(TimePoint time) const {
    return impl_->evaluator->get_matching_rule(time);
}

// Time-based queries
std::optional<TimePoint> OpeningHours::get_next_change(
    TimePoint time,
    std::optional<TimePoint> max_time
) const {
    TimePoint max = max_time.value_or(time + std::chrono::days{366 * 5});
    return impl_->evaluator->get_next_change(time, max);
}

std::vector<OpenInterval> OpeningHours::get_open_intervals(
    TimePoint from,
    TimePoint to
) const {
    return impl_->evaluator->get_open_intervals(from, to);
}

std::pair<int64_t, int64_t> OpeningHours::get_open_duration(
    TimePoint from,
    TimePoint to
) const {
    return impl_->evaluator->get_open_duration(from, to);
}

// Utilities
std::vector<ParseWarning> OpeningHours::get_warnings() const {
    return impl_->warnings;
}

std::string OpeningHours::prettify() const {
    return impl_->evaluator->prettify();
}

bool OpeningHours::is_week_stable() const {
    return impl_->evaluator->is_week_stable();
}

bool OpeningHours::is_equal_to(const OpeningHours& other, TimePoint start) const {
    // Compare states over 1 year
    auto end = start + std::chrono::days{366};
    auto iter_time = start;

    while (iter_time < end) {
        auto state1 = get_state(iter_time);
        auto state2 = other.get_state(iter_time);

        if (state1 != state2) {
            return false;
        }

        // Advance to next change in either schedule
        auto next1 = get_next_change(iter_time, end);
        auto next2 = other.get_next_change(iter_time, end);

        if (next1 && next2) {
            iter_time = std::min(*next1, *next2);
        } else if (next1) {
            iter_time = *next1;
        } else if (next2) {
            iter_time = *next2;
        } else {
            break;
        }
    }

    return true;
}

// Iterator implementation
OpeningHours::Iterator::Iterator(const OpeningHours& oh, TimePoint start)
    : oh_(&oh)
    , current_time_(start)
    , current_state_(oh.impl_->evaluator->get_state(start))
    , prev_state_(current_state_) {}

bool OpeningHours::Iterator::advance(std::optional<TimePoint> limit) {
    auto next = oh_->get_next_change(current_time_, limit);
    if (!next) {
        return false;
    }

    prev_state_ = current_state_;
    current_time_ = *next;
    current_state_ = oh_->impl_->evaluator->get_state(current_time_);

    return true;
}

void OpeningHours::Iterator::set_date(TimePoint time) {
    current_time_ = time;
    current_state_ = oh_->impl_->evaluator->get_state(time);
}

OpeningHours::Iterator OpeningHours::get_iterator(TimePoint start) const {
    return Iterator(*this, start);
}

// Global initialization
namespace {
    bool g_initialized = false;
    std::filesystem::path g_holiday_data_dir;
}

void initialize(const std::filesystem::path& holiday_data_dir) {
    if (g_initialized) return;

    g_holiday_data_dir = holiday_data_dir;

    if (!holiday_data_dir.empty()) {
        get_holiday_database().load_from_directory(holiday_data_dir);
    }

    g_initialized = true;
}

}  // namespace opening_hours
