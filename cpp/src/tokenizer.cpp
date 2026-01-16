#include "opening_hours/tokenizer.hpp"

#include <cctype>
#include <charconv>

namespace opening_hours {

namespace {

// Case-insensitive character comparison
bool iequal(char a, char b) {
    return std::tolower(static_cast<unsigned char>(a)) ==
           std::tolower(static_cast<unsigned char>(b));
}

// Case-insensitive string comparison
bool iequal_str(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (!iequal(a[i], b[i])) return false;
    }
    return true;
}

// Check if character is alphabetic
bool is_alpha(char c) {
    return std::isalpha(static_cast<unsigned char>(c));
}

// Check if character is digit
bool is_digit(char c) {
    return std::isdigit(static_cast<unsigned char>(c));
}

// Check if character is alphanumeric
bool is_alnum(char c) {
    return std::isalnum(static_cast<unsigned char>(c));
}

}  // namespace

// Error correction entries
const std::vector<Tokenizer::CorrectionEntry>& Tokenizer::get_corrections() {
    static const std::vector<CorrectionEntry> corrections = {
        // Common separators - handled in try_operator now
        {"to", "-"}, {"till", "-"}, {"until", "-"},
        {"and", ","}, {"&", ","},

        // Common keywords
        {"always", "24/7"}, {"nonstop", "24/7"}, {"24x7", "24/7"},
        {"daily", "Mo-Su"}, {"everyday", "Mo-Su"},
        {"weekends", "Sa,Su"}, {"weekend", "Sa,Su"},
        {"holidays", "PH"}, {"holiday", "PH"},
        {"midnight", "00:00"}, {"midday", "12:00"},

        // German
        {"täglich", "Mo-Su"}, {"feiertag", "PH"}, {"feiertagen", "PH"},
        {"geschlossen", "off"}, {"geöffnet", ""},

        // Weekday long forms (English)
        {"sunday", "Su"}, {"monday", "Mo"}, {"tuesday", "Tu"},
        {"wednesday", "We"}, {"thursday", "Th"}, {"friday", "Fr"}, {"saturday", "Sa"},
        {"sun", "Su"}, {"mon", "Mo"}, {"tue", "Tu"}, {"wed", "We"},
        {"thu", "Th"}, {"fri", "Fr"}, {"sat", "Sa"},
        {"tues", "Tu"}, {"weds", "We"}, {"thur", "Th"}, {"thurs", "Th"},

        // German weekdays
        {"sonntag", "Su"}, {"montag", "Mo"}, {"dienstag", "Tu"},
        {"mittwoch", "We"}, {"donnerstag", "Th"}, {"freitag", "Fr"}, {"samstag", "Sa"},

        // French weekdays
        {"dimanche", "Su"}, {"lundi", "Mo"}, {"mardi", "Tu"},
        {"mercredi", "We"}, {"jeudi", "Th"}, {"vendredi", "Fr"}, {"samedi", "Sa"},

        // Month long forms
        {"january", "Jan"}, {"february", "Feb"}, {"march", "Mar"},
        {"april", "Apr"}, {"june", "Jun"}, {"july", "Jul"},
        {"august", "Aug"}, {"september", "Sep"}, {"october", "Oct"},
        {"november", "Nov"}, {"december", "Dec"},

        // Time variables
        {"sundown", "sunset"},

        // AM/PM markers (handled specially in try_number)
        {"hrs", ""}, {"h", ""}, {"uhr", ""},
    };
    return corrections;
}

Tokenizer::Tokenizer(std::string_view input) : input_(input) {}

std::vector<Token> Tokenizer::tokenize() {
    std::vector<Token> result;
    while (!at_end()) {
        auto tok = next_token();
        if (tok.type == TokenType::End) break;
        result.push_back(tok);  // Include Invalid tokens for parser to detect
    }
    result.push_back(Token{TokenType::End, 0, pos_});
    return result;
}

Token Tokenizer::next_token() {
    skip_whitespace();
    if (at_end()) {
        return Token{TokenType::End, 0, pos_};
    }

    size_t start_pos = pos_;

    // Try 24/7 first (before operators)
    if (match_string("24/7")) {
        return Token{TokenType::TwentyFourSeven, 0, start_pos};
    }

    // Try operators first (multi-char ones)
    if (auto tok = try_operator()) {
        return *tok;
    }

    // Try comment
    if (auto tok = try_comment()) {
        return *tok;
    }

    // Try number
    if (auto tok = try_number()) {
        return *tok;
    }

    // Try keyword
    if (auto tok = try_keyword()) {
        return *tok;
    }

    // Unknown character - try error correction or skip
    char c = current();
    advance();
    warn(std::string("Unknown character: '") + c + "'");
    return Token{TokenType::Invalid, 0, start_pos};
}

Token Tokenizer::peek_token() {
    size_t saved_pos = pos_;
    auto tok = next_token();
    pos_ = saved_pos;
    return tok;
}

void Tokenizer::skip_whitespace() {
    while (!at_end() && std::isspace(static_cast<unsigned char>(current()))) {
        advance();
    }
}

std::optional<Token> Tokenizer::try_keyword() {
    if (!is_alpha(current())) {
        return std::nullopt;
    }

    size_t start = pos_;

    // Collect the word
    while (!at_end() && is_alnum(current())) {
        advance();
    }

    std::string_view word = input_.substr(start, pos_ - start);

    // Check weekdays
    for (const auto& entry : kWeekdays) {
        if (iequal_str(word, entry.keyword)) {
            return Token{entry.type, entry.value, start};
        }
    }

    // Check months
    for (const auto& entry : kMonths) {
        if (iequal_str(word, entry.keyword)) {
            return Token{entry.type, entry.value, start};
        }
    }

    // Check time variables
    for (const auto& entry : kTimeVars) {
        if (iequal_str(word, entry.keyword)) {
            return Token{entry.type, entry.value, start};
        }
    }

    // Check states
    for (const auto& entry : kStates) {
        if (iequal_str(word, entry.keyword)) {
            return Token{entry.type, entry.value, start};
        }
    }

    // Check special keywords
    if (iequal_str(word, "week")) {
        return Token{TokenType::Week, 0, start};
    }
    if (iequal_str(word, "ph")) {
        return Token{TokenType::Holiday, 0, start};  // 0 = PH
    }
    if (iequal_str(word, "sh")) {
        return Token{TokenType::Holiday, 1, start};  // 1 = SH
    }
    if (iequal_str(word, "easter")) {
        return Token{TokenType::Event, 0, start};
    }
    if (iequal_str(word, "day") || iequal_str(word, "days")) {
        return Token{TokenType::CalcDay, 0, start};
    }

    // Check error corrections
    for (const auto& corr : get_corrections()) {
        if (iequal_str(word, corr.wrong)) {
            warn(std::string("Corrected '") + std::string(word) + "' to '" +
                 std::string(corr.correct) + "'");
            // Re-tokenize the correction
            if (!corr.correct.empty()) {
                pos_ = start;  // Reset position
                // Insert correction (simplified - just handle common cases)
                if (corr.correct == "24/7") {
                    pos_ = start + word.size();
                    return Token{TokenType::TwentyFourSeven, 0, start};
                }
                // For weekday/month corrections, re-lookup
                for (const auto& entry : kWeekdays) {
                    if (iequal_str(corr.correct, entry.keyword)) {
                        pos_ = start + word.size();
                        return Token{entry.type, entry.value, start};
                    }
                }
                for (const auto& entry : kMonths) {
                    if (iequal_str(corr.correct, entry.keyword)) {
                        pos_ = start + word.size();
                        return Token{entry.type, entry.value, start};
                    }
                }
            }
            // Skip the word if correction is empty
            return std::nullopt;
        }
    }

    // Unknown word - return Invalid token
    warn(std::string("Unknown keyword: '") + std::string(word) + "'");
    return Token{TokenType::Invalid, 0, start};
}

std::optional<Token> Tokenizer::try_number() {
    if (!is_digit(current())) {
        return std::nullopt;
    }

    size_t start = pos_;

    // Collect digits
    while (!at_end() && is_digit(current())) {
        advance();
    }

    std::string_view num_str = input_.substr(start, pos_ - start);
    int32_t value = 0;
    std::from_chars(num_str.data(), num_str.data() + num_str.size(), value);

    // Check if it's a year (4 digits, >= 1900)
    if (num_str.size() == 4 && value >= 1900) {
        return Token{TokenType::Year, value, start};
    }

    return Token{TokenType::Number, value, start};
}

std::optional<Token> Tokenizer::try_comment() {
    char c = current();
    // Handle standard ASCII quotes only in char comparison
    // Unicode quotes will be handled via string matching
    if (c != '"' && c != '\'') {
        // Check for Unicode quotes (multi-byte UTF-8)
        if (!match_string("\xe2\x80\x9c") &&  // Left double quote "
            !match_string("\xe2\x80\x9d") &&  // Right double quote "
            !match_string("\xe2\x80\x9e")) {  // Double low quote „
            return std::nullopt;
        }
        // Unicode quote matched, pos_ advanced by match_string
        size_t start = pos_ - 3;  // Account for 3-byte UTF-8 sequence
        size_t content_start = pos_;

        // Find closing quote
        while (!at_end()) {
            if (current() == '"' || current() == '\'' ||
                match_string("\xe2\x80\x9c") ||
                match_string("\xe2\x80\x9d") ||
                match_string("\xe2\x80\x9e")) {
                break;
            }
            advance();
        }

        std::string_view content = input_.substr(content_start, pos_ - content_start);
        return Token{TokenType::Comment, content, start};
    }

    size_t start = pos_;
    advance();  // Skip opening quote

    size_t content_start = pos_;

    // Find closing quote
    while (!at_end()) {
        char ch = current();
        if (ch == '"' || ch == '\'') {
            break;
        }
        advance();
    }

    std::string_view content = input_.substr(content_start, pos_ - content_start);

    if (!at_end()) {
        advance();  // Skip closing quote
    }

    return Token{TokenType::Comment, content, start};
}

std::optional<Token> Tokenizer::try_operator() {
    size_t start = pos_;
    char c = current();

    // Multi-character operators
    if (c == '|' && peek() == '|') {
        advance(2);
        return Token{TokenType::FallbackSep, 0, start};
    }

    // Check for Unicode dashes (UTF-8 encoded)
    // En-dash (–) = E2 80 93, Em-dash (—) = E2 80 94
    if (match_string("\xe2\x80\x93") || match_string("\xe2\x80\x94")) {
        return Token{TokenType::RangeSep, 0, start};
    }

    // Single character operators
    switch (c) {
        case ':':
            advance();
            return Token{TokenType::TimeSep, 0, start};
        case '-':
            advance();
            return Token{TokenType::RangeSep, 0, start};
        case ',':
            advance();
            return Token{TokenType::ListSep, 0, start};
        case ';':
            advance();
            return Token{TokenType::RuleSep, 0, start};
        case '+':
            advance();
            return Token{TokenType::Plus, 0, start};
        case '/':
            advance();
            return Token{TokenType::Slash, 0, start};
        case '(':
            advance();
            return Token{TokenType::OpenParen, 0, start};
        case ')':
            advance();
            return Token{TokenType::CloseParen, 0, start};
        case '[':
            advance();
            return Token{TokenType::OpenBracket, 0, start};
        case ']':
            advance();
            return Token{TokenType::CloseBracket, 0, start};
        default:
            return std::nullopt;
    }
}

bool Tokenizer::match_string(std::string_view str) {
    if (pos_ + str.size() > input_.size()) {
        return false;
    }
    for (size_t i = 0; i < str.size(); ++i) {
        if (!iequal(input_[pos_ + i], str[i])) {
            return false;
        }
    }
    // Make sure it's not followed by alphanumeric (for keywords)
    if (pos_ + str.size() < input_.size() &&
        is_alnum(input_[pos_ + str.size()])) {
        return false;
    }
    advance(str.size());
    return true;
}

void Tokenizer::warn(std::string_view message) {
    warnings_.push_back(ParseWarning{pos_, std::string(message)});
}

}  // namespace opening_hours
