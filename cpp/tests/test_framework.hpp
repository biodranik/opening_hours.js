// Simple test framework with custom macros
#pragma once

#include <chrono>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

// Test exceptions
class TestFailure : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class TestSkipped : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Test function type
using TestFunc = std::function<void()>;

// Test entry
struct TestEntry {
    const char* name;
    TestFunc func;
};

// Test registry
class TestRegistry {
public:
    static TestRegistry& instance();

    void register_test(const char* name, TestFunc func);
    int run_all();

private:
    std::vector<TestEntry> tests_;
};

// Auto-registration helper
struct TestRegistrar {
    TestRegistrar(const char* name, TestFunc func) {
        TestRegistry::instance().register_test(name, func);
    }
};

// ============================================================================
// Test macros
// ============================================================================

// Define a test
#define TEST(suite, name) \
    void test_##suite##_##name(); \
    static TestRegistrar registrar_##suite##_##name(#suite "." #name, test_##suite##_##name); \
    void test_##suite##_##name()

// Basic assertions
#define EXPECT_TRUE(expr) \
    do { \
        if (!(expr)) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected true: " << #expr; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

#define EXPECT_FALSE(expr) \
    do { \
        if (expr) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected false: " << #expr; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

// Helper to convert enums to int for printing
template<typename T>
auto to_printable(T val) {
    if constexpr (std::is_enum_v<T>) {
        return static_cast<std::underlying_type_t<T>>(val);
    } else {
        return val;
    }
}

// Equality assertions
#define EXPECT_EQ(expected, actual) \
    do { \
        auto exp_ = (expected); \
        auto act_ = (actual); \
        if (exp_ != act_) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected: " << to_printable(exp_) << ", Actual: " << to_printable(act_); \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

#define EXPECT_NE(expected, actual) \
    do { \
        auto exp_ = (expected); \
        auto act_ = (actual); \
        if (exp_ == act_) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected not equal: " << to_printable(exp_); \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

// Comparison assertions
#define EXPECT_LT(a, b) \
    do { \
        auto a_ = (a); \
        auto b_ = (b); \
        if (!(a_ < b_)) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected " << a_ << " < " << b_; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

#define EXPECT_LE(a, b) \
    do { \
        auto a_ = (a); \
        auto b_ = (b); \
        if (!(a_ <= b_)) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected " << a_ << " <= " << b_; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

#define EXPECT_GT(a, b) \
    do { \
        auto a_ = (a); \
        auto b_ = (b); \
        if (!(a_ > b_)) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected " << a_ << " > " << b_; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

#define EXPECT_GE(a, b) \
    do { \
        auto a_ = (a); \
        auto b_ = (b); \
        if (!(a_ >= b_)) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected " << a_ << " >= " << b_; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

// String assertions
#define EXPECT_STREQ(expected, actual) \
    do { \
        std::string exp_ = (expected); \
        std::string act_ = (actual); \
        if (exp_ != act_) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected: \"" << exp_ << "\", Actual: \"" << act_ << "\""; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

// Exception assertions
#define EXPECT_THROW(expr, exception_type) \
    do { \
        bool caught = false; \
        try { \
            expr; \
        } catch (const exception_type&) { \
            caught = true; \
        } catch (...) { \
        } \
        if (!caught) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected " #exception_type " from: " #expr; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

#define EXPECT_NO_THROW(expr) \
    do { \
        try { \
            expr; \
        } catch (const std::exception& e) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Unexpected exception: " << e.what(); \
            throw TestFailure(ss.str()); \
        } catch (...) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Unexpected unknown exception"; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

// Optional assertions
#define EXPECT_HAS_VALUE(opt) \
    do { \
        if (!(opt).has_value()) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected optional to have value: " #opt; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

#define EXPECT_NO_VALUE(opt) \
    do { \
        if ((opt).has_value()) { \
            std::ostringstream ss; \
            ss << __FILE__ << ":" << __LINE__ << ": Expected optional to be empty: " #opt; \
            throw TestFailure(ss.str()); \
        } \
    } while(0)

// Skip test
#define SKIP_TEST(reason) throw TestSkipped(reason)

// Fail immediately
#define FAIL(message) \
    do { \
        std::ostringstream ss; \
        ss << __FILE__ << ":" << __LINE__ << ": " << message; \
        throw TestFailure(ss.str()); \
    } while(0)

// ============================================================================
// Test helpers for opening_hours
// ============================================================================

#include "opening_hours/opening_hours.hpp"

namespace test_helpers {

// Parse date string "YYYY-MM-DD HH:MM" to TimePoint
inline opening_hours::TimePoint parse_time(const char* str) {
    int year, month, day, hour = 0, minute = 0;

    if (std::sscanf(str, "%d-%d-%d %d:%d", &year, &month, &day, &hour, &minute) >= 3) {
        std::chrono::year_month_day ymd{
            std::chrono::year{year},
            std::chrono::month{static_cast<unsigned>(month)},
            std::chrono::day{static_cast<unsigned>(day)}
        };
        return std::chrono::sys_days{ymd} +
               std::chrono::hours{hour} +
               std::chrono::minutes{minute};
    }

    throw std::runtime_error(std::string("Invalid time format: ") + str);
}

// Short alias
inline opening_hours::TimePoint t(const char* str) {
    return parse_time(str);
}

// Check if opening_hours is open at a specific time string
inline bool is_open_at(const opening_hours::OpeningHours& oh, const char* time_str) {
    return oh.is_open(parse_time(time_str));
}

// Check if opening_hours is closed at a specific time string
inline bool is_closed_at(const opening_hours::OpeningHours& oh, const char* time_str) {
    return !oh.is_open(parse_time(time_str)) && !oh.is_unknown(parse_time(time_str));
}

// Get state as string at a time
inline std::string state_at(const opening_hours::OpeningHours& oh, const char* time_str) {
    return oh.get_state_string(parse_time(time_str));
}

}  // namespace test_helpers
