// Tool to test parsing of opening_hours strings from a file
// Reads opening_hours.txt from the build directory, attempts to parse each line,
// and reports failures and statistics.

#include "opening_hours/opening_hours.hpp"
#include <fstream>
#include <iostream>
#include <string>

using namespace opening_hours;

int main(int argc, char* argv[]) {
    std::string filename = "opening_hours.txt";
    if (argc > 1) {
        filename = argv[1];
    }

    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file: " << filename << std::endl;
        return 1;
    }

    size_t total = 0;
    size_t passed = 0;
    size_t failed = 0;
    std::string line;

    while (std::getline(file, line)) {
        // Skip empty lines and comments
        if (line.empty() || line[0] == '#') {
            continue;
        }

        ++total;

        auto result = OpeningHours::try_parse(line);
        if (result.has_value()) {
            ++passed;
        } else {
            ++failed;
            std::cout << line << std::endl;
        }
    }

    // Print summary to stderr so it doesn't mix with failed lines
    std::cerr << "\n========== Summary ==========\n";
    std::cerr << "Total lines:  " << total << std::endl;
    std::cerr << "Passed:       " << passed << " ("
              << (total > 0 ? (100.0 * passed / total) : 0.0) << "%)" << std::endl;
    std::cerr << "Failed:       " << failed << " ("
              << (total > 0 ? (100.0 * failed / total) : 0.0) << "%)" << std::endl;

    return failed > 0 ? 1 : 0;
}
