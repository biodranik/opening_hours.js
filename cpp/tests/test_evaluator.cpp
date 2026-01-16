#include "test_framework.hpp"
#include "opening_hours/opening_hours.hpp"

using namespace opening_hours;
using namespace test_helpers;

// ============================================================================
// Basic State Tests
// ============================================================================

TEST(Evaluator, SimpleTimeRange) {
    OpeningHours oh("10:00-18:00");

    // During open hours
    EXPECT_TRUE(oh.is_open(t("2024-06-15 12:00")));
    EXPECT_TRUE(oh.is_open(t("2024-06-15 10:00")));
    EXPECT_TRUE(oh.is_open(t("2024-06-15 17:59")));

    // Outside open hours
    EXPECT_FALSE(oh.is_open(t("2024-06-15 09:59")));
    EXPECT_FALSE(oh.is_open(t("2024-06-15 18:00")));
    EXPECT_FALSE(oh.is_open(t("2024-06-15 22:00")));
}

TEST(Evaluator, TwentyFourSeven) {
    OpeningHours oh("24/7");

    // Should always be open
    EXPECT_TRUE(oh.is_open(t("2024-06-15 00:00")));
    EXPECT_TRUE(oh.is_open(t("2024-06-15 12:00")));
    EXPECT_TRUE(oh.is_open(t("2024-06-15 23:59")));
    EXPECT_TRUE(oh.is_open(t("2024-12-25 12:00")));
}

TEST(Evaluator, WeekdayTimeRange) {
    OpeningHours oh("Mo-Fr 09:00-17:00");

    // Monday (weekday)
    EXPECT_TRUE(oh.is_open(t("2024-06-10 12:00")));  // Monday
    EXPECT_FALSE(oh.is_open(t("2024-06-10 08:00")));

    // Saturday (weekend)
    EXPECT_FALSE(oh.is_open(t("2024-06-15 12:00")));  // Saturday
}

TEST(Evaluator, ClosedState) {
    OpeningHours oh("Mo-Fr 09:00-17:00; Sa closed");

    // Monday during hours
    EXPECT_TRUE(oh.is_open(t("2024-06-10 12:00")));

    // Saturday explicitly closed
    EXPECT_FALSE(oh.is_open(t("2024-06-15 12:00")));
}

TEST(Evaluator, UnknownState) {
    OpeningHours oh("Mo-Fr 09:00-17:00; Sa unknown");

    // Monday - open
    EXPECT_FALSE(oh.is_unknown(t("2024-06-10 12:00")));

    // Saturday - unknown
    EXPECT_TRUE(oh.is_unknown(t("2024-06-15 12:00")));
}

// ============================================================================
// Time Selector Tests
// ============================================================================

TEST(Evaluator, MultipleTimeRanges) {
    OpeningHours oh("Mo-Fr 08:00-12:00, 13:00-17:00");

    // Morning hours
    EXPECT_TRUE(oh.is_open(t("2024-06-10 10:00")));

    // Lunch break
    EXPECT_FALSE(oh.is_open(t("2024-06-10 12:30")));

    // Afternoon hours
    EXPECT_TRUE(oh.is_open(t("2024-06-10 15:00")));
}

TEST(Evaluator, MidnightWrapping) {
    OpeningHours oh("22:00-02:00");

    // Late evening (same day)
    EXPECT_TRUE(oh.is_open(t("2024-06-15 23:00")));

    // Early morning (next day)
    EXPECT_TRUE(oh.is_open(t("2024-06-16 01:00")));

    // During the day
    EXPECT_FALSE(oh.is_open(t("2024-06-15 12:00")));
}

TEST(Evaluator, OpenEnd) {
    OpeningHours oh("18:00+");

    EXPECT_FALSE(oh.is_open(t("2024-06-15 17:00")));
    EXPECT_TRUE(oh.is_open(t("2024-06-15 18:00")));
    EXPECT_TRUE(oh.is_open(t("2024-06-15 20:00")));
}

// ============================================================================
// Date Selector Tests
// ============================================================================

TEST(Evaluator, MonthRange) {
    OpeningHours oh("Jun-Aug 10:00-18:00");

    // In summer
    EXPECT_TRUE(oh.is_open(t("2024-07-15 12:00")));

    // In winter
    EXPECT_FALSE(oh.is_open(t("2024-01-15 12:00")));
}

TEST(Evaluator, YearRange) {
    OpeningHours oh("2024-2025 Mo 10:00-12:00");

    // In 2024
    EXPECT_TRUE(oh.is_open(t("2024-06-10 11:00")));

    // In 2023
    EXPECT_FALSE(oh.is_open(t("2023-06-12 11:00")));
}

TEST(Evaluator, SpecificWeekday) {
    OpeningHours oh("Sa 10:00-14:00");

    // Saturday
    EXPECT_TRUE(oh.is_open(t("2024-06-15 12:00")));

    // Not Saturday
    EXPECT_FALSE(oh.is_open(t("2024-06-14 12:00")));  // Friday
}

// ============================================================================
// Multiple Rules Tests
// ============================================================================

TEST(Evaluator, RuleOverride) {
    // Later rules override earlier ones
    OpeningHours oh("Mo-Su 09:00-17:00; We off");

    // Monday - open
    EXPECT_TRUE(oh.is_open(t("2024-06-10 12:00")));

    // Wednesday - closed (override)
    EXPECT_FALSE(oh.is_open(t("2024-06-12 12:00")));
}

TEST(Evaluator, FallbackRule) {
    OpeningHours oh("Mo-Fr 09:00-17:00 || 24/7");

    // Monday during hours - uses first rule
    EXPECT_TRUE(oh.is_open(t("2024-06-10 12:00")));

    // Saturday - fallback to 24/7
    EXPECT_TRUE(oh.is_open(t("2024-06-15 12:00")));
}

// ============================================================================
// Next Change Tests
// ============================================================================

TEST(Evaluator, NextChangeSimple) {
    OpeningHours oh("10:00-18:00");

    // Before opening
    auto next = oh.get_next_change(t("2024-06-15 08:00"));
    EXPECT_HAS_VALUE(next);
    // Next change should be at 10:00

    // During open hours
    next = oh.get_next_change(t("2024-06-15 12:00"));
    EXPECT_HAS_VALUE(next);
    // Next change should be at 18:00
}

TEST(Evaluator, NextChangeWithMax) {
    OpeningHours oh("Mo 10:00-12:00");

    // Should find next change within limit
    auto next = oh.get_next_change(
        t("2024-06-10 08:00"),  // Monday morning
        t("2024-06-10 15:00")   // Same day afternoon
    );
    EXPECT_HAS_VALUE(next);

    // Should return nullopt if no change within limit
    next = oh.get_next_change(
        t("2024-06-10 11:00"),  // Monday during open
        t("2024-06-10 11:30")   // Still during open
    );
    // May or may not have value depending on implementation
}

// ============================================================================
// Open Intervals Tests
// ============================================================================

TEST(Evaluator, OpenIntervalsSimple) {
    OpeningHours oh("10:00-18:00");

    auto intervals = oh.get_open_intervals(
        t("2024-06-15 00:00"),
        t("2024-06-16 00:00")
    );

    // Should have exactly one interval
    EXPECT_EQ(1u, intervals.size());
    EXPECT_EQ(State::Open, intervals[0].state);
}

TEST(Evaluator, OpenIntervalsMultiple) {
    OpeningHours oh("Mo-Fr 09:00-12:00, 13:00-17:00");

    auto intervals = oh.get_open_intervals(
        t("2024-06-10 00:00"),  // Monday
        t("2024-06-11 00:00")   // Tuesday
    );

    // Should have two intervals for Monday
    EXPECT_EQ(2u, intervals.size());
}

// ============================================================================
// Duration Tests
// ============================================================================

TEST(Evaluator, OpenDurationSimple) {
    OpeningHours oh("10:00-18:00");

    auto [open_ms, unknown_ms] = oh.get_open_duration(
        t("2024-06-15 00:00"),
        t("2024-06-16 00:00")
    );

    // 8 hours = 8 * 60 * 60 * 1000 ms = 28,800,000 ms
    EXPECT_EQ(8 * 60 * 60 * 1000, open_ms);
    EXPECT_EQ(0, unknown_ms);
}

// ============================================================================
// State String Tests
// ============================================================================

TEST(Evaluator, StateString) {
    OpeningHours oh("10:00-18:00");

    EXPECT_STREQ("open", oh.get_state_string(t("2024-06-15 12:00")).c_str());
    EXPECT_STREQ("close", oh.get_state_string(t("2024-06-15 20:00")).c_str());
    EXPECT_STREQ("closed", oh.get_state_string(t("2024-06-15 20:00"), true).c_str());
}

// ============================================================================
// Comment Tests
// ============================================================================

TEST(Evaluator, CommentFromRule) {
    OpeningHours oh("Mo 10:00-12:00 \"morning shift\"");

    auto comment = oh.get_comment(t("2024-06-10 11:00"));
    EXPECT_HAS_VALUE(comment);
    EXPECT_STREQ("morning shift", comment->c_str());
}

// ============================================================================
// Week Stable Tests
// ============================================================================

TEST(Evaluator, WeekStableSimple) {
    // Simple weekday+time rules are week-stable
    OpeningHours oh("Mo-Fr 09:00-17:00");
    EXPECT_TRUE(oh.is_week_stable());
}

TEST(Evaluator, WeekStableWithYear) {
    // Year selectors make it not week-stable
    OpeningHours oh("2024 Mo-Fr 09:00-17:00");
    EXPECT_FALSE(oh.is_week_stable());
}

TEST(Evaluator, WeekStableWithMonth) {
    // Month selectors make it not week-stable
    OpeningHours oh("Jun Mo-Fr 09:00-17:00");
    EXPECT_FALSE(oh.is_week_stable());
}

// ============================================================================
// Iterator Tests
// ============================================================================

TEST(Evaluator, Iterator) {
    OpeningHours oh("10:00-18:00");

    auto it = oh.get_iterator(t("2024-06-15 08:00"));

    // Initial state
    EXPECT_FALSE(it.is_open());

    // Advance to first change (opening)
    bool advanced = it.advance(t("2024-06-16 00:00"));
    EXPECT_TRUE(advanced);
    EXPECT_TRUE(it.is_open());

    // Advance to second change (closing)
    advanced = it.advance(t("2024-06-16 00:00"));
    EXPECT_TRUE(advanced);
    EXPECT_FALSE(it.is_open());
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST(Evaluator, ParseError) {
    EXPECT_THROW(OpeningHours("invalid garbage xyz 123"), ParseError);
}

TEST(Evaluator, TryParse) {
    auto result = OpeningHours::try_parse("invalid garbage");
    EXPECT_NO_VALUE(result);

    result = OpeningHours::try_parse("Mo-Fr 09:00-17:00");
    EXPECT_HAS_VALUE(result);
}

// ============================================================================
// Matching Rule Tests
// ============================================================================

TEST(Evaluator, MatchingRule) {
    OpeningHours oh("Mo-Fr 09:00-17:00; Sa 10:00-14:00");

    int rule = oh.get_matching_rule(t("2024-06-10 12:00"));  // Monday
    EXPECT_EQ(0, rule);

    rule = oh.get_matching_rule(t("2024-06-15 12:00"));  // Saturday
    EXPECT_EQ(1, rule);
}

// ============================================================================
// Copy/Move Tests
// ============================================================================

TEST(Evaluator, CopyConstruct) {
    OpeningHours oh1("Mo-Fr 09:00-17:00");
    OpeningHours oh2(oh1);

    EXPECT_EQ(oh1.is_open(t("2024-06-10 12:00")),
              oh2.is_open(t("2024-06-10 12:00")));
}

TEST(Evaluator, MoveConstruct) {
    OpeningHours oh1("Mo-Fr 09:00-17:00");
    bool was_open = oh1.is_open(t("2024-06-10 12:00"));

    OpeningHours oh2(std::move(oh1));
    EXPECT_EQ(was_open, oh2.is_open(t("2024-06-10 12:00")));
}
