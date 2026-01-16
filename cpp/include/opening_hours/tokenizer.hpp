// Tokenizer (lexer) for opening_hours strings
#pragma once

#include "types.hpp"
#include <array>

namespace opening_hours {

// Tokenizer for opening_hours value strings
class Tokenizer {
public:
    explicit Tokenizer(std::string_view input);

    // Get all tokens
    [[nodiscard]] std::vector<Token> tokenize();

    // Get next token (for streaming)
    [[nodiscard]] Token next_token();

    // Peek at next token without consuming
    [[nodiscard]] Token peek_token();

    // Current position in input
    [[nodiscard]] size_t position() const { return pos_; }

    // Get any warnings generated during tokenization
    [[nodiscard]] const std::vector<ParseWarning>& warnings() const { return warnings_; }

private:
    std::string_view input_;
    size_t pos_ = 0;
    std::vector<ParseWarning> warnings_;

    // Skip whitespace
    void skip_whitespace();

    // Try to match a keyword, returning the token type and value
    [[nodiscard]] std::optional<Token> try_keyword();

    // Try to match a number
    [[nodiscard]] std::optional<Token> try_number();

    // Try to match a quoted comment
    [[nodiscard]] std::optional<Token> try_comment();

    // Try to match an operator/separator
    [[nodiscard]] std::optional<Token> try_operator();

    // Character at current position (or '\0' if at end)
    [[nodiscard]] char current() const {
        return pos_ < input_.size() ? input_[pos_] : '\0';
    }

    // Character at offset from current position
    [[nodiscard]] char peek(size_t offset = 1) const {
        size_t idx = pos_ + offset;
        return idx < input_.size() ? input_[idx] : '\0';
    }

    // Advance position
    void advance(size_t count = 1) { pos_ += count; }

    // Check if at end
    [[nodiscard]] bool at_end() const { return pos_ >= input_.size(); }

    // Try to match string (case-insensitive)
    [[nodiscard]] bool match_string(std::string_view str);

    // Match exact bytes (for UTF-8 sequences)
    [[nodiscard]] bool match_bytes(std::string_view bytes);

    // Add warning
    void warn(std::string_view message);

    // Keyword lookup tables
    struct KeywordEntry {
        std::string_view keyword;
        TokenType type;
        int32_t value;  // For weekday/month indices
    };

    static constexpr std::array<KeywordEntry, 7> kWeekdays = {{
        {"su", TokenType::Weekday, 0},
        {"mo", TokenType::Weekday, 1},
        {"tu", TokenType::Weekday, 2},
        {"we", TokenType::Weekday, 3},
        {"th", TokenType::Weekday, 4},
        {"fr", TokenType::Weekday, 5},
        {"sa", TokenType::Weekday, 6},
    }};

    static constexpr std::array<KeywordEntry, 12> kMonths = {{
        {"jan", TokenType::Month, 0},
        {"feb", TokenType::Month, 1},
        {"mar", TokenType::Month, 2},
        {"apr", TokenType::Month, 3},
        {"may", TokenType::Month, 4},
        {"jun", TokenType::Month, 5},
        {"jul", TokenType::Month, 6},
        {"aug", TokenType::Month, 7},
        {"sep", TokenType::Month, 8},
        {"oct", TokenType::Month, 9},
        {"nov", TokenType::Month, 10},
        {"dec", TokenType::Month, 11},
    }};

    static constexpr std::array<KeywordEntry, 4> kTimeVars = {{
        {"sunrise", TokenType::TimeVar, 0},
        {"sunset", TokenType::TimeVar, 1},
        {"dawn", TokenType::TimeVar, 2},
        {"dusk", TokenType::TimeVar, 3},
    }};

    static constexpr std::array<KeywordEntry, 4> kStates = {{
        {"open", TokenType::StateKeyword, static_cast<int32_t>(State::Open)},
        {"closed", TokenType::StateKeyword, static_cast<int32_t>(State::Closed)},
        {"off", TokenType::StateKeyword, static_cast<int32_t>(State::Closed)},
        {"unknown", TokenType::StateKeyword, static_cast<int32_t>(State::Unknown)},
    }};

    // Error correction map for common mistakes
    struct CorrectionEntry {
        std::string_view wrong;
        std::string_view correct;
    };

    static const std::vector<CorrectionEntry>& get_corrections();
};

}  // namespace opening_hours
