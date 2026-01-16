// Simple test framework with custom macros

#include "test_framework.hpp"

#include <cstdlib>
#include <iostream>

// Global test registry
TestRegistry& TestRegistry::instance() {
    static TestRegistry registry;
    return registry;
}

void TestRegistry::register_test(const char* name, TestFunc func) {
    tests_.push_back({name, func});
}

int TestRegistry::run_all() {
    int passed = 0;
    int failed = 0;
    int skipped = 0;

    std::cout << "Running " << tests_.size() << " tests...\n\n";

    for (const auto& test : tests_) {
        std::cout << "[ RUN      ] " << test.name << "\n";

        try {
            test.func();
            std::cout << "[       OK ] " << test.name << "\n";
            ++passed;
        } catch (const TestSkipped& e) {
            std::cout << "[  SKIPPED ] " << test.name << ": " << e.what() << "\n";
            ++skipped;
        } catch (const TestFailure& e) {
            std::cout << "[  FAILED  ] " << test.name << "\n";
            std::cout << "             " << e.what() << "\n";
            ++failed;
        } catch (const std::exception& e) {
            std::cout << "[  FAILED  ] " << test.name << "\n";
            std::cout << "             Exception: " << e.what() << "\n";
            ++failed;
        } catch (...) {
            std::cout << "[  FAILED  ] " << test.name << "\n";
            std::cout << "             Unknown exception\n";
            ++failed;
        }
    }

    std::cout << "\n==========================================================\n";
    std::cout << "Results: " << passed << " passed, " << failed << " failed";
    if (skipped > 0) {
        std::cout << ", " << skipped << " skipped";
    }
    std::cout << "\n";

    return failed > 0 ? EXIT_FAILURE : EXIT_SUCCESS;
}

int main() {
    return TestRegistry::instance().run_all();
}
