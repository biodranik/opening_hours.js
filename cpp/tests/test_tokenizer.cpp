#include "test_framework.hpp"
#include "opening_hours/tokenizer.hpp"

using namespace opening_hours;

TEST(Tokenizer, EmptyInput) {
    Tokenizer tokenizer("");
    auto tokens = tokenizer.tokenize();
    EXPECT_EQ(1u, tokens.size());
    EXPECT_EQ(TokenType::End, tokens[0].type);
}

TEST(Tokenizer, SimpleTime) {
    Tokenizer tokenizer("10:00-18:00");
    auto tokens = tokenizer.tokenize();

    // 10 : 00 - 18 : 00 End
    EXPECT_GE(tokens.size(), 7u);
    EXPECT_EQ(TokenType::Number, tokens[0].type);
    EXPECT_EQ(10, tokens[0].as_int());
    EXPECT_EQ(TokenType::TimeSep, tokens[1].type);
    EXPECT_EQ(TokenType::Number, tokens[2].type);
    EXPECT_EQ(0, tokens[2].as_int());
    EXPECT_EQ(TokenType::RangeSep, tokens[3].type);
}

TEST(Tokenizer, Weekdays) {
    Tokenizer tokenizer("Mo-Fr");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 3u);
    EXPECT_EQ(TokenType::Weekday, tokens[0].type);
    EXPECT_EQ(1, tokens[0].as_int());  // Mo = 1
    EXPECT_EQ(TokenType::RangeSep, tokens[1].type);
    EXPECT_EQ(TokenType::Weekday, tokens[2].type);
    EXPECT_EQ(5, tokens[2].as_int());  // Fr = 5
}

TEST(Tokenizer, TwentyFourSeven) {
    Tokenizer tokenizer("24/7");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 1u);
    EXPECT_EQ(TokenType::TwentyFourSeven, tokens[0].type);
}

TEST(Tokenizer, Holiday) {
    Tokenizer tokenizer("PH");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 1u);
    EXPECT_EQ(TokenType::Holiday, tokens[0].type);
    EXPECT_EQ(0, tokens[0].as_int());  // PH = 0
}

TEST(Tokenizer, SchoolHoliday) {
    Tokenizer tokenizer("SH");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 1u);
    EXPECT_EQ(TokenType::Holiday, tokens[0].type);
    EXPECT_EQ(1, tokens[0].as_int());  // SH = 1
}

TEST(Tokenizer, Month) {
    Tokenizer tokenizer("Jan");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 1u);
    EXPECT_EQ(TokenType::Month, tokens[0].type);
    EXPECT_EQ(0, tokens[0].as_int());  // Jan = 0
}

TEST(Tokenizer, Months) {
    Tokenizer tokenizer("Dec");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 1u);
    EXPECT_EQ(TokenType::Month, tokens[0].type);
    EXPECT_EQ(11, tokens[0].as_int());  // Dec = 11
}

TEST(Tokenizer, TimeVariable) {
    Tokenizer tokenizer("sunrise-sunset");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 3u);
    EXPECT_EQ(TokenType::TimeVar, tokens[0].type);
    EXPECT_EQ(TokenType::RangeSep, tokens[1].type);
    EXPECT_EQ(TokenType::TimeVar, tokens[2].type);
}

TEST(Tokenizer, StateKeywords) {
    Tokenizer tokenizer("open");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 1u);
    EXPECT_EQ(TokenType::StateKeyword, tokens[0].type);
}

TEST(Tokenizer, Comment) {
    Tokenizer tokenizer("\"closed for lunch\"");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 1u);
    EXPECT_EQ(TokenType::Comment, tokens[0].type);
    EXPECT_STREQ("closed for lunch", std::string(tokens[0].as_string()).c_str());
}

TEST(Tokenizer, ComplexExpression) {
    Tokenizer tokenizer("Mo-Fr 08:00-12:00,13:00-17:30; Sa 10:00-14:00");
    auto tokens = tokenizer.tokenize();

    // Should have many tokens without errors
    EXPECT_GT(tokens.size(), 10u);
    EXPECT_EQ(TokenType::End, tokens.back().type);
}

TEST(Tokenizer, YearRange) {
    Tokenizer tokenizer("2020-2025");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 3u);
    EXPECT_EQ(TokenType::Year, tokens[0].type);
    EXPECT_EQ(2020, tokens[0].as_int());
    EXPECT_EQ(TokenType::RangeSep, tokens[1].type);
    EXPECT_EQ(TokenType::Year, tokens[2].type);
    EXPECT_EQ(2025, tokens[2].as_int());
}

TEST(Tokenizer, WeekSelector) {
    Tokenizer tokenizer("week 01-10");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 4u);
    EXPECT_EQ(TokenType::Week, tokens[0].type);
}

TEST(Tokenizer, FallbackSeparator) {
    Tokenizer tokenizer("Mo-Fr || 24/7");
    auto tokens = tokenizer.tokenize();

    bool found_fallback = false;
    for (const auto& tok : tokens) {
        if (tok.type == TokenType::FallbackSep) {
            found_fallback = true;
            break;
        }
    }
    EXPECT_TRUE(found_fallback);
}

TEST(Tokenizer, OpenEndPlus) {
    Tokenizer tokenizer("10:00+");
    auto tokens = tokenizer.tokenize();

    // Should have 10 : 00 + End
    EXPECT_GE(tokens.size(), 4u);
    bool found_plus = false;
    for (const auto& tok : tokens) {
        if (tok.type == TokenType::Plus) {
            found_plus = true;
            break;
        }
    }
    EXPECT_TRUE(found_plus);
}

TEST(Tokenizer, Easter) {
    Tokenizer tokenizer("easter");
    auto tokens = tokenizer.tokenize();

    EXPECT_GE(tokens.size(), 1u);
    EXPECT_EQ(TokenType::Event, tokens[0].type);
}

TEST(Tokenizer, PositionTracking) {
    Tokenizer tokenizer("Mo-Fr 10:00");
    auto tokens = tokenizer.tokenize();

    // First token should be at position 0
    EXPECT_EQ(0u, tokens[0].position);

    // Check later tokens have increasing positions
    for (size_t i = 1; i < tokens.size() - 1; ++i) {
        EXPECT_GT(tokens[i].position, tokens[i-1].position);
    }
}
