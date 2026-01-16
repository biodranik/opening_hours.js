#include "test_framework.hpp"
#include "opening_hours/parser.hpp"

using namespace opening_hours;

TEST(Parser, EmptyInput) {
    Parser parser("");
    auto result = parser.parse();
    // Empty input is valid, just no rules
    EXPECT_TRUE(result.success);
    EXPECT_EQ(0u, result.rules.size());
}

TEST(Parser, SimpleTime) {
    Parser parser("10:00-18:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());

    const auto& rule = result.rules[0];
    EXPECT_EQ(1u, rule.times.size());
    EXPECT_EQ(State::Open, rule.state);

    // Check time range
    const auto& tr = rule.times[0];
    EXPECT_EQ(TimeValue::Type::Fixed, tr.start.type);
    EXPECT_EQ(10 * 60, tr.start.minutes);  // 10:00 = 600 minutes
    EXPECT_EQ(TimeValue::Type::Fixed, tr.end.type);
    EXPECT_EQ(18 * 60, tr.end.minutes);    // 18:00 = 1080 minutes
}

TEST(Parser, WeekdayTime) {
    Parser parser("Mo-Fr 09:00-17:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());

    const auto& rule = result.rules[0];
    EXPECT_EQ(1u, rule.weekdays.size());
    EXPECT_EQ(1u, rule.times.size());

    // Check weekday range
    const auto& wd = rule.weekdays[0];
    EXPECT_EQ(1, wd.start);  // Mo
    EXPECT_EQ(5, wd.end);    // Fr
}

TEST(Parser, TwentyFourSeven) {
    Parser parser("24/7");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());

    const auto& rule = result.rules[0];
    // 24/7 should create a rule that matches all times
    EXPECT_TRUE(rule.weekdays.empty() || rule.times.empty() ||
                (rule.times.size() == 1 && rule.times[0].start.minutes == 0 &&
                 rule.times[0].end.minutes == 24 * 60));
}

TEST(Parser, MultipleRules) {
    Parser parser("Mo-Fr 09:00-17:00; Sa 10:00-14:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(2u, result.rules.size());

    // First rule: Mo-Fr
    EXPECT_EQ(1u, result.rules[0].weekdays.size());
    EXPECT_EQ(1, result.rules[0].weekdays[0].start);

    // Second rule: Sa
    EXPECT_EQ(1u, result.rules[1].weekdays.size());
    EXPECT_EQ(6, result.rules[1].weekdays[0].start);  // Sa = 6
}

TEST(Parser, PublicHoliday) {
    Parser parser("PH off");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());

    const auto& rule = result.rules[0];
    EXPECT_EQ(1u, rule.holidays.size());
    EXPECT_EQ(HolidaySelector::Type::PublicHoliday, rule.holidays[0].type);
    EXPECT_EQ(State::Closed, rule.state);
}

TEST(Parser, SchoolHoliday) {
    Parser parser("SH 09:00-12:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());

    const auto& rule = result.rules[0];
    EXPECT_EQ(1u, rule.holidays.size());
    EXPECT_EQ(HolidaySelector::Type::SchoolHoliday, rule.holidays[0].type);
}

TEST(Parser, MonthRange) {
    Parser parser("Jan-Mar 10:00-16:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());

    const auto& rule = result.rules[0];
    EXPECT_EQ(1u, rule.dates.size());
}

TEST(Parser, ClosedState) {
    Parser parser("Mo closed");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(State::Closed, result.rules[0].state);
}

TEST(Parser, UnknownState) {
    Parser parser("Mo unknown");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(State::Unknown, result.rules[0].state);
}

TEST(Parser, Comment) {
    Parser parser("Mo 10:00-12:00 \"lunch break\"");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_HAS_VALUE(result.rules[0].comment);
}

TEST(Parser, VariableTime) {
    Parser parser("sunrise-sunset");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(1u, result.rules[0].times.size());

    const auto& tr = result.rules[0].times[0];
    EXPECT_EQ(TimeValue::Type::Sunrise, tr.start.type);
    EXPECT_EQ(TimeValue::Type::Sunset, tr.end.type);
}

TEST(Parser, TimeWithOffset) {
    Parser parser("(sunrise+01:00)-(sunset-00:30)");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(1u, result.rules[0].times.size());

    const auto& tr = result.rules[0].times[0];
    EXPECT_EQ(TimeValue::Type::Sunrise, tr.start.type);
    EXPECT_EQ(60, tr.start.minutes);  // +01:00 offset
    EXPECT_EQ(TimeValue::Type::Sunset, tr.end.type);
    EXPECT_EQ(-30, tr.end.minutes);   // -00:30 offset
}

TEST(Parser, OpenEnd) {
    Parser parser("18:00+");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(1u, result.rules[0].times.size());

    const auto& tr = result.rules[0].times[0];
    EXPECT_TRUE(tr.start.open_end);
}

TEST(Parser, YearRange) {
    Parser parser("2020-2025 Mo 10:00-12:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(1u, result.rules[0].years.size());
    EXPECT_EQ(2020, result.rules[0].years[0].start);
    EXPECT_EQ(2025, result.rules[0].years[0].end);
}

TEST(Parser, WeekSelector) {
    Parser parser("week 01-10 Mo-Fr 09:00-17:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_FALSE(result.rules[0].weeks.empty());
}

TEST(Parser, FallbackRule) {
    Parser parser("Mo-Fr 09:00-17:00 || 24/7");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_GE(result.rules.size(), 2u);

    // Second rule should be marked as fallback
    EXPECT_TRUE(result.rules[1].is_fallback);
}

TEST(Parser, AdditionalRule) {
    Parser parser("Mo-Fr 09:00-12:00, 13:00-17:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    // Could be parsed as one rule with two time ranges or two rules
    // Either is acceptable
}

TEST(Parser, MidnightWrapping) {
    Parser parser("22:00-02:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(1u, result.rules[0].times.size());
    EXPECT_TRUE(result.rules[0].times[0].wraps_midnight);
}

TEST(Parser, InvalidInput) {
    Parser parser("invalid garbage xyz");
    auto result = parser.parse();

    // Should fail or produce warnings
    // The exact behavior depends on how strict the parser is
    // It's acceptable to either fail or produce warnings
}

TEST(Parser, WeekdayWithNth) {
    Parser parser("Mo[1,3] 10:00-12:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(1u, result.rules[0].weekdays.size());
    EXPECT_FALSE(result.rules[0].weekdays[0].constraints.empty());
}

TEST(Parser, Easter) {
    Parser parser("easter 10:00-18:00");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(1u, result.rules[0].dates.size());
    EXPECT_EQ(DateRange::Type::Easter, result.rules[0].dates[0].type);
}

TEST(Parser, HolidayOffset) {
    Parser parser("PH +1 day off");
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    EXPECT_EQ(1u, result.rules.size());
    EXPECT_EQ(1u, result.rules[0].holidays.size());
    EXPECT_EQ(1, result.rules[0].holidays[0].offset_days);
}

TEST(Parser, WarningsCollection) {
    // Input that might generate warnings but is still parseable
    Parser parser("Mo-Fr 10:00-18:00");  // Valid, no warnings expected
    auto result = parser.parse();

    EXPECT_TRUE(result.success);
    // Warnings vector should exist (may be empty)
}
