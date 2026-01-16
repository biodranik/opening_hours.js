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
        {"to", "-"}, {"till", "-"}, {"until", "-"}, {"bis", "-"},
        {"and", ","}, {"&", ","},
        {"as", "-"}, {"às", "-"}, {"ás", "-"}, {"a", "-"},  // Portuguese/Spanish
        {"до", "-"},  // Russian "to"

        // Common keywords
        {"always", "24/7"}, {"nonstop", "24/7"}, {"24x7", "24/7"},
        {"daily", "Mo-Su"}, {"everyday", "Mo-Su"}, {"alldays", "Mo-Su"},
        {"weekends", "Sa,Su"}, {"weekend", "Sa,Su"},
        {"weekdays", "Mo-Fr"}, {"weekday", "Mo-Fr"},
        {"holidays", "PH"}, {"holiday", "PH"},
        {"midnight", "00:00"}, {"midday", "12:00"}, {"noon", "12:00"},

        // German
        {"täglich", "Mo-Su"}, {"feiertag", "PH"}, {"feiertagen", "PH"},
        {"geschlossen", "off"}, {"geöffnet", ""}, {"uhr", ""},

        // Weekday long forms (English)
        {"sunday", "Su"}, {"monday", "Mo"}, {"tuesday", "Tu"},
        {"wednesday", "We"}, {"thursday", "Th"}, {"friday", "Fr"}, {"saturday", "Sa"},
        {"sun", "Su"}, {"mon", "Mo"}, {"tue", "Tu"}, {"wed", "We"},
        {"thu", "Th"}, {"fri", "Fr"}, {"sat", "Sa"},
        {"tues", "Tu"}, {"weds", "We"}, {"thur", "Th"}, {"thurs", "Th"},

        // German weekdays
        {"sonntag", "Su"}, {"montag", "Mo"}, {"dienstag", "Tu"},
        {"mittwoch", "We"}, {"donnerstag", "Th"}, {"freitag", "Fr"}, {"samstag", "Sa"},
        {"so", "Su"}, {"di", "Tu"}, {"mi", "We"}, {"do", "Th"},

        // French weekdays
        {"dimanche", "Su"}, {"lundi", "Mo"}, {"mardi", "Tu"},
        {"mercredi", "We"}, {"jeudi", "Th"}, {"vendredi", "Fr"}, {"samedi", "Sa"},
        {"dim", "Su"}, {"lun", "Mo"}, {"mar", "Tu"}, {"mer", "We"},
        {"jeu", "Th"}, {"ven", "Fr"}, {"sam", "Sa"},

        // Spanish weekdays
        {"domingo", "Su"}, {"lunes", "Mo"}, {"martes", "Tu"},
        {"miércoles", "We"}, {"miercoles", "We"}, {"jueves", "Th"},
        {"viernes", "Fr"}, {"sábado", "Sa"}, {"sabado", "Sa"},

        // Italian weekdays
        {"domenica", "Su"}, {"lunedì", "Mo"}, {"lunedi", "Mo"},
        {"martedì", "Tu"}, {"martedi", "Tu"}, {"mercoledì", "We"}, {"mercoledi", "We"},
        {"giovedì", "Th"}, {"giovedi", "Th"}, {"venerdì", "Fr"}, {"venerdi", "Fr"},

        // Portuguese weekdays
        {"domingo", "Su"}, {"segunda", "Mo"}, {"terça", "Tu"}, {"terca", "Tu"},
        {"quarta", "We"}, {"quinta", "Th"}, {"sexta", "Fr"},

        // Month long forms
        {"january", "Jan"}, {"february", "Feb"}, {"march", "Mar"},
        {"april", "Apr"}, {"june", "Jun"}, {"july", "Jul"},
        {"august", "Aug"}, {"september", "Sep"}, {"october", "Oct"},
        {"november", "Nov"}, {"december", "Dec"},

        // Time variables
        {"sundown", "sunset"},

        // Time unit markers (to be ignored)
        {"hrs", ""}, {"h", ""}, {"hr", ""}, {"hour", ""}, {"hours", ""},

        // Seasons (common non-standard)
        {"summer", "Jun-Aug"}, {"winter", "Dec-Feb"},
        {"spring", "Mar-May"}, {"autumn", "Sep-Nov"}, {"fall", "Sep-Nov"},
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
    // Check for full-width digits (０-９) = EF BC 90 to EF BC 99
    bool is_fullwidth = false;
    if (static_cast<unsigned char>(current()) == 0xef &&
        pos_ + 2 < input_.size() &&
        static_cast<unsigned char>(input_[pos_ + 1]) == 0xbc) {
        unsigned char third = static_cast<unsigned char>(input_[pos_ + 2]);
        if (third >= 0x90 && third <= 0x99) {
            is_fullwidth = true;
        }
    }

    if (!is_digit(current()) && !is_fullwidth) {
        return std::nullopt;
    }

    size_t start = pos_;
    int32_t value = 0;

    // Collect digits (both regular and full-width)
    while (!at_end()) {
        if (is_digit(current())) {
            value = value * 10 + (current() - '0');
            advance();
        } else if (static_cast<unsigned char>(current()) == 0xef &&
                   pos_ + 2 < input_.size() &&
                   static_cast<unsigned char>(input_[pos_ + 1]) == 0xbc) {
            unsigned char third = static_cast<unsigned char>(input_[pos_ + 2]);
            if (third >= 0x90 && third <= 0x99) {
                value = value * 10 + (third - 0x90);
                advance(3);
            } else {
                break;
            }
        } else {
            break;
        }
    }

    // Check for AM/PM suffix or 'h' for hour marker (case insensitive)
    bool is_pm = false;
    bool has_ampm = false;
    if (!at_end()) {
        char c1 = std::tolower(static_cast<unsigned char>(current()));
        char c2 = std::tolower(static_cast<unsigned char>(peek()));

        if ((c1 == 'a' && c2 == 'm') || (c1 == 'p' && c2 == 'm')) {
            is_pm = (c1 == 'p');
            has_ampm = true;
            advance(2);
        } else if (c1 == 'a' || c1 == 'p') {
            // Just 'a' or 'p' followed by non-alpha
            if (!is_alpha(c2)) {
                is_pm = (c1 == 'p');
                has_ampm = true;
                advance();
            }
        } else if (c1 == 'h' && !is_alpha(c2)) {
            // 'h' as hour marker (e.g., 07h, 22h)
            advance();  // Skip 'h', value stays as-is
        }
    }

    // Adjust for PM (add 12 hours if not 12, 12pm stays 12, 12am becomes 0)
    if (has_ampm) {
        if (is_pm && value < 12) {
            value += 12;
        } else if (!is_pm && value == 12) {
            value = 0;
        }
    }

    // Check if it's a year (4 digits, >= 1900, not modified by AM/PM)
    size_t digit_count = pos_ - start;
    if (is_fullwidth) digit_count = digit_count / 3;  // Each full-width char is 3 bytes
    if (!has_ampm && digit_count == 4 && value >= 1900) {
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
        if (!match_bytes("\xe2\x80\x9c") &&  // Left double quote "
            !match_bytes("\xe2\x80\x9d") &&  // Right double quote "
            !match_bytes("\xe2\x80\x9e")) {  // Double low quote „
            return std::nullopt;
        }
        // Unicode quote matched, pos_ advanced by match_bytes
        size_t start = pos_ - 3;  // Account for 3-byte UTF-8 sequence
        size_t content_start = pos_;

        // Find closing quote
        while (!at_end()) {
            if (current() == '"' || current() == '\'' ||
                match_bytes("\xe2\x80\x9c") ||
                match_bytes("\xe2\x80\x9d") ||
                match_bytes("\xe2\x80\x9e")) {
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

    // Check for Unicode dashes and special characters (UTF-8 encoded)
    // En-dash (–) = E2 80 93, Em-dash (—) = E2 80 94
    // Minus sign (−) = E2 88 92
    // Arrow (→) = E2 86 92
    if (match_bytes("\xe2\x80\x93") || match_bytes("\xe2\x80\x94") ||
        match_bytes("\xe2\x88\x92") || match_bytes("\xe2\x86\x92")) {
        return Token{TokenType::RangeSep, 0, start};
    }

    // Full-width colon (：) = EF BC 9A
    if (match_bytes("\xef\xbc\x9a")) {
        return Token{TokenType::TimeSep, 0, start};
    }

    // Full-width tilde (～) = EF BD 9E, Wave dash = E3 80 9C
    // Regular tilde (~) handled below
    if (match_bytes("\xef\xbd\x9e") || match_bytes("\xe3\x80\x9c")) {
        return Token{TokenType::RangeSep, 0, start};
    }

    // Full-width numbers (０-９) are common in Japanese
    // Check for full-width digits and convert to regular digits
    // ０ = EF BC 90 through ９ = EF BC 99
    if (static_cast<unsigned char>(c) == 0xef &&
        pos_ + 2 < input_.size() &&
        static_cast<unsigned char>(input_[pos_ + 1]) == 0xbc) {
        unsigned char third = static_cast<unsigned char>(input_[pos_ + 2]);
        if (third >= 0x90 && third <= 0x99) {
            // This is a full-width digit, let try_number handle it
            return std::nullopt;
        }
    }

    // Single character operators
    switch (c) {
        case ':':
            advance();
            return Token{TokenType::TimeSep, 0, start};
        case '.':
            // Period can be time separator (06.30 instead of 06:30)
            // Only treat as time separator if surrounded by digits
            if (pos_ > 0 && is_digit(input_[pos_ - 1]) && is_digit(peek())) {
                advance();
                return Token{TokenType::TimeSep, 0, start};
            }
            return std::nullopt;
        case '-':
            advance();
            return Token{TokenType::RangeSep, 0, start};
        case '~':
            // Tilde as range separator (common in Asian locales)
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

// Match exact bytes (for UTF-8 sequences)
bool Tokenizer::match_bytes(std::string_view bytes) {
    if (pos_ + bytes.size() > input_.size()) {
        return false;
    }
    for (size_t i = 0; i < bytes.size(); ++i) {
        if (input_[pos_ + i] != bytes[i]) {
            return false;
        }
    }
    advance(bytes.size());
    return true;
}

void Tokenizer::warn(std::string_view message) {
    warnings_.push_back(ParseWarning{pos_, std::string(message)});
}

}  // namespace opening_hours
