#include "opening_hours/holidays.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace opening_hours {

namespace {

// Simple YAML parser for holiday files
// Only handles the specific format used in holiday definitions

struct YamlLine {
    int indent;
    std::string key;
    std::string value;
    bool is_list_item;
};

YamlLine parse_yaml_line(std::string_view line) {
    YamlLine result{0, "", "", false};

    // Count leading spaces
    size_t i = 0;
    while (i < line.size() && line[i] == ' ') {
        ++result.indent;
        ++i;
    }

    if (i >= line.size() || line[i] == '#') {
        return result;  // Empty or comment
    }

    // Check for list item
    if (line[i] == '-') {
        result.is_list_item = true;
        ++i;
        while (i < line.size() && line[i] == ' ') ++i;
    }

    // Parse key
    size_t key_start = i;
    while (i < line.size() && line[i] != ':' && line[i] != '{') {
        ++i;
    }

    if (i > key_start) {
        result.key = std::string(line.substr(key_start, i - key_start));
        // Trim trailing spaces from key
        while (!result.key.empty() && result.key.back() == ' ') {
            result.key.pop_back();
        }
    }

    // Skip colon and spaces
    if (i < line.size() && line[i] == ':') {
        ++i;
        while (i < line.size() && line[i] == ' ') ++i;
    }

    // Rest is value
    if (i < line.size()) {
        result.value = std::string(line.substr(i));
        // Remove trailing whitespace and quotes
        while (!result.value.empty() &&
               (result.value.back() == ' ' || result.value.back() == '\r')) {
            result.value.pop_back();
        }
        // Remove quotes
        if (result.value.size() >= 2 &&
            (result.value.front() == '"' || result.value.front() == '\'')) {
            result.value = result.value.substr(1, result.value.size() - 2);
        }
    }

    return result;
}

// Parse inline JSON-like object: {"name": "...", "fixed_date": [1, 1]}
PublicHolidayDef parse_holiday_object(std::string_view json) {
    PublicHolidayDef def;

    // Simple parsing - find key-value pairs
    size_t pos = 0;
    while (pos < json.size()) {
        // Find key
        size_t quote_start = json.find('"', pos);
        if (quote_start == std::string_view::npos) break;

        size_t quote_end = json.find('"', quote_start + 1);
        if (quote_end == std::string_view::npos) break;

        std::string key(json.substr(quote_start + 1, quote_end - quote_start - 1));
        pos = quote_end + 1;

        // Find colon
        size_t colon = json.find(':', pos);
        if (colon == std::string_view::npos) break;
        pos = colon + 1;

        // Skip whitespace
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) ++pos;

        if (key == "name") {
            // String value
            size_t val_start = json.find('"', pos);
            size_t val_end = json.find('"', val_start + 1);
            if (val_start != std::string_view::npos && val_end != std::string_view::npos) {
                def.name = std::string(json.substr(val_start + 1, val_end - val_start - 1));
                pos = val_end + 1;
            }
        } else if (key == "fixed_date") {
            // Array [month, day]
            size_t arr_start = json.find('[', pos);
            size_t arr_end = json.find(']', arr_start);
            if (arr_start != std::string_view::npos && arr_end != std::string_view::npos) {
                std::string arr(json.substr(arr_start + 1, arr_end - arr_start - 1));
                int month = 0, day = 0;
                if (sscanf(arr.c_str(), "%d, %d", &month, &day) == 2 ||
                    sscanf(arr.c_str(), "%d,%d", &month, &day) == 2) {
                    def.fixed_date = MonthDay{static_cast<int8_t>(month - 1), static_cast<int8_t>(day)};
                }
                pos = arr_end + 1;
            }
        } else if (key == "variable_date") {
            // String value
            size_t val_start = json.find('"', pos);
            size_t val_end = json.find('"', val_start + 1);
            if (val_start != std::string_view::npos && val_end != std::string_view::npos) {
                std::string var(json.substr(val_start + 1, val_end - val_start - 1));
                if (var == "easter") {
                    def.variable_type = PublicHolidayDef::VariableType::Easter;
                }
                pos = val_end + 1;
            }
        } else if (key == "offset") {
            // Number
            int offset = 0;
            size_t num_start = pos;
            while (num_start < json.size() &&
                   (json[num_start] == ' ' || json[num_start] == '-')) ++num_start;
            if (sscanf(std::string(json.substr(num_start)).c_str(), "%d", &offset) == 1) {
                if (json[pos] == '-' || (pos > 0 && json[pos-1] == '-')) {
                    offset = -offset;
                }
                def.variable_param1 = static_cast<int8_t>(offset);
            }
        } else if (key == "only_states") {
            // Array of strings
            size_t arr_start = json.find('[', pos);
            size_t arr_end = json.find(']', arr_start);
            if (arr_start != std::string_view::npos && arr_end != std::string_view::npos) {
                std::string arr(json.substr(arr_start + 1, arr_end - arr_start - 1));
                // Parse state names
                std::istringstream iss(arr);
                std::string state;
                while (std::getline(iss, state, ',')) {
                    // Trim and remove quotes
                    size_t start = state.find_first_not_of(" \t\"'");
                    size_t end = state.find_last_not_of(" \t\"'");
                    if (start != std::string::npos && end != std::string::npos) {
                        def.only_states.push_back(state.substr(start, end - start + 1));
                    }
                }
                pos = arr_end + 1;
            }
        }
    }

    return def;
}

}  // namespace

// Global holiday database instance
HolidayDatabase& get_holiday_database() {
    static HolidayDatabase db;
    return db;
}

bool HolidayDatabase::load_from_directory(const std::filesystem::path& dir) {
    if (!std::filesystem::exists(dir)) {
        return false;
    }

    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (entry.path().extension() == ".yaml" || entry.path().extension() == ".yml") {
            load_from_file(entry.path());
        }
    }

    return true;
}

bool HolidayDatabase::load_from_file(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();

    // Extract country code from filename (e.g., "de.yaml" -> "de")
    std::string country_code = path.stem().string();

    return parse_yaml_content(content, country_code);
}

bool HolidayDatabase::parse_yaml_content(std::string_view content, std::string_view country_code) {
    HolidayData country_data;
    std::string current_state;
    HolidayData* current_target = &country_data;
    std::string current_section;
    SchoolHolidayDef current_sh;

    std::string content_str{content};
    std::istringstream stream{content_str};
    std::string line;

    while (std::getline(stream, line)) {
        auto parsed = parse_yaml_line(line);

        if (parsed.key.empty() && parsed.value.empty()) {
            continue;
        }

        // Top-level keys
        if (parsed.indent == 0 && !parsed.is_list_item) {
            if (parsed.key == "PH") {
                current_section = "PH";
            } else if (parsed.key == "SH") {
                current_section = "SH";
            } else if (parsed.key == "_nominatim_url" || parsed.key == "_state_code") {
                // Skip metadata
            } else if (!parsed.key.empty() && parsed.value.empty()) {
                // State name
                current_state = parsed.key;
                state_holidays_[std::string(country_code)][current_state] = HolidayData{};
                current_target = &state_holidays_[std::string(country_code)][current_state];
                current_target->state_code = current_state;
            }
        } else if (parsed.is_list_item) {
            if (current_section == "PH") {
                // Parse public holiday definition
                if (parsed.value.front() == '{') {
                    auto def = parse_holiday_object(parsed.value);
                    current_target->public_holidays.push_back(def);
                }
            } else if (current_section == "SH") {
                // School holiday name
                if (parsed.key == "name") {
                    if (!current_sh.name.empty()) {
                        current_target->school_holidays.push_back(current_sh);
                    }
                    current_sh = SchoolHolidayDef{};
                    current_sh.name = parsed.value;
                }
            }
        } else if (parsed.indent > 0) {
            // State-level section or year data
            if (parsed.key == "PH") {
                current_section = "PH";
            } else if (parsed.key == "SH") {
                current_section = "SH";
            } else if (current_section == "SH" && !current_sh.name.empty()) {
                // Year data for school holidays
                int year = 0;
                if (sscanf(parsed.key.c_str(), "%d", &year) == 1 && year >= 1900) {
                    // Parse date array [m1, d1, m2, d2, ...]
                    std::vector<std::array<int8_t, 4>> ranges;
                    std::string arr = parsed.value;
                    if (!arr.empty() && arr.front() == '[') {
                        arr = arr.substr(1, arr.size() - 2);
                    }

                    std::vector<int> nums;
                    std::istringstream iss(arr);
                    std::string num;
                    while (std::getline(iss, num, ',')) {
                        int n = 0;
                        if (sscanf(num.c_str(), "%d", &n) == 1) {
                            nums.push_back(n);
                        }
                    }

                    // Group into ranges of 4 (start_month, start_day, end_month, end_day)
                    for (size_t i = 0; i + 3 < nums.size(); i += 4) {
                        ranges.push_back({
                            static_cast<int8_t>(nums[i]),
                            static_cast<int8_t>(nums[i+1]),
                            static_cast<int8_t>(nums[i+2]),
                            static_cast<int8_t>(nums[i+3])
                        });
                    }

                    if (!ranges.empty()) {
                        current_sh.ranges[year] = ranges;
                    }
                }
            }
        }
    }

    // Save last school holiday
    if (!current_sh.name.empty()) {
        current_target->school_holidays.push_back(current_sh);
    }

    country_holidays_[std::string(country_code)] = std::move(country_data);
    return true;
}

const HolidayData* HolidayDatabase::get_holidays(
    std::string_view country_code,
    std::string_view state
) const {
    auto cc = std::string(country_code);

    if (!state.empty()) {
        auto it = state_holidays_.find(cc);
        if (it != state_holidays_.end()) {
            auto state_it = it->second.find(std::string(state));
            if (state_it != it->second.end()) {
                return &state_it->second;
            }
        }
    }

    auto it = country_holidays_.find(cc);
    return it != country_holidays_.end() ? &it->second : nullptr;
}

std::vector<std::pair<std::chrono::year_month_day, std::string>>
HolidayDatabase::get_public_holidays_for_year(
    std::string_view country_code,
    std::string_view state,
    int year
) const {
    std::vector<std::pair<std::chrono::year_month_day, std::string>> result;

    const HolidayData* data = get_holidays(country_code, state);
    if (!data) {
        data = get_holidays(country_code, "");
    }
    if (!data) return result;

    for (const auto& def : data->public_holidays) {
        // Check state restriction
        if (!def.only_states.empty()) {
            bool found = std::ranges::any_of(def.only_states,
                [&state](const std::string& s) { return s == state; });
            if (!found) continue;
        }

        std::chrono::year_month_day date;

        if (def.fixed_date) {
            date = std::chrono::year{year}/
                   std::chrono::month{static_cast<unsigned>(def.fixed_date->month + 1)}/
                   std::chrono::day{static_cast<unsigned>(def.fixed_date->day)};
        } else {
            switch (def.variable_type) {
                case PublicHolidayDef::VariableType::Easter:
                    date = easter_date(year);
                    if (def.variable_param1 != 0) {
                        auto sd = std::chrono::sys_days{date};
                        sd += std::chrono::days{def.variable_param1};
                        date = std::chrono::year_month_day{sd};
                    }
                    break;

                case PublicHolidayDef::VariableType::OrthodoxEaster:
                    date = orthodox_easter_date(year);
                    break;

                case PublicHolidayDef::VariableType::FirstWeekdayOfMonth:
                    date = first_weekday_of_month(year, def.variable_param1, def.variable_param2);
                    break;

                case PublicHolidayDef::VariableType::LastWeekdayOfMonth:
                    date = last_weekday_of_month(year, def.variable_param1, def.variable_param2);
                    break;

                case PublicHolidayDef::VariableType::SpringEquinox:
                    date = spring_equinox(year);
                    break;

                case PublicHolidayDef::VariableType::AutumnalEquinox:
                    date = autumnal_equinox(year);
                    break;

                default:
                    continue;
            }
        }

        result.emplace_back(date, def.name);
    }

    // Sort by date
    std::ranges::sort(result, [](const auto& a, const auto& b) {
        return a.first < b.first;
    });

    return result;
}

std::optional<std::string> HolidayDatabase::is_public_holiday(
    std::string_view country_code,
    std::string_view state,
    std::chrono::year_month_day date
) const {
    int year = static_cast<int>(date.year());
    auto holidays = get_public_holidays_for_year(country_code, state, year);

    for (const auto& [hdate, name] : holidays) {
        if (hdate == date) {
            return name;
        }
    }

    return std::nullopt;
}

std::vector<std::pair<std::chrono::year_month_day, std::chrono::year_month_day>>
HolidayDatabase::get_school_holidays_for_year(
    std::string_view country_code,
    std::string_view state,
    int year
) const {
    std::vector<std::pair<std::chrono::year_month_day, std::chrono::year_month_day>> result;

    const HolidayData* data = get_holidays(country_code, state);
    if (!data) return result;

    for (const auto& sh : data->school_holidays) {
        auto it = sh.ranges.find(year);
        if (it != sh.ranges.end()) {
            for (const auto& range : it->second) {
                auto start = std::chrono::year{year}/
                             std::chrono::month{static_cast<unsigned>(range[0])}/
                             std::chrono::day{static_cast<unsigned>(range[1])};
                auto end = std::chrono::year{year}/
                           std::chrono::month{static_cast<unsigned>(range[2])}/
                           std::chrono::day{static_cast<unsigned>(range[3])};
                result.emplace_back(start, end);
            }
        }
    }

    return result;
}

bool HolidayDatabase::is_school_holiday(
    std::string_view country_code,
    std::string_view state,
    std::chrono::year_month_day date
) const {
    int year = static_cast<int>(date.year());
    auto ranges = get_school_holidays_for_year(country_code, state, year);

    for (const auto& [start, end] : ranges) {
        if (date >= start && date <= end) {
            return true;
        }
    }

    return false;
}

// Easter calculation (Computus algorithm)
std::chrono::year_month_day HolidayDatabase::easter_date(int year) {
    int a = year % 19;
    int b = year / 100;
    int c = year % 100;
    int d = b / 4;
    int e = b % 4;
    int f = (b + 8) / 25;
    int g = (b - f + 1) / 3;
    int h = (19 * a + b - d - g + 15) % 30;
    int i = c / 4;
    int k = c % 4;
    int l = (32 + 2 * e + 2 * i - h - k) % 7;
    int m = (a + 11 * h + 22 * l) / 451;
    int month = (h + l - 7 * m + 114) / 31;
    int day = ((h + l - 7 * m + 114) % 31) + 1;

    return std::chrono::year{year}/std::chrono::month{static_cast<unsigned>(month)}/
           std::chrono::day{static_cast<unsigned>(day)};
}

// Orthodox Easter (Julian calendar converted to Gregorian)
std::chrono::year_month_day HolidayDatabase::orthodox_easter_date(int year) {
    int a = year % 4;
    int b = year % 7;
    int c = year % 19;
    int d = (19 * c + 15) % 30;
    int e = (2 * a + 4 * b - d + 34) % 7;
    int month = (d + e + 114) / 31;
    int day = ((d + e + 114) % 31) + 1;

    // Convert from Julian to Gregorian (add 13 days for 1900-2099)
    auto julian = std::chrono::year{year}/std::chrono::month{static_cast<unsigned>(month)}/
                  std::chrono::day{static_cast<unsigned>(day)};
    auto gregorian = std::chrono::sys_days{julian} + std::chrono::days{13};

    return std::chrono::year_month_day{gregorian};
}

// Spring equinox (for Japan)
std::chrono::year_month_day HolidayDatabase::spring_equinox(int year) {
    // Simplified calculation based on year ranges
    struct Rule { int from, to; int mod4_check; int day_if_match, day_otherwise; };
    static constexpr Rule rules[] = {
        {1900, 1923, 3, 22, 21},
        {1924, 1959, -1, 21, 21},
        {1960, 1991, 0, 20, 21},
        {1992, 2023, 0, 20, 21},  // Also mod4==1 gives 20
        {2024, 2055, 3, 21, 20},
        {2056, 2091, -1, 20, 20},
        {2092, 2099, 0, 19, 20},
    };

    for (const auto& r : rules) {
        if (year >= r.from && year <= r.to) {
            int day = (r.mod4_check >= 0 && year % 4 == r.mod4_check) ? r.day_if_match : r.day_otherwise;
            return std::chrono::year{year}/std::chrono::March/std::chrono::day{static_cast<unsigned>(day)};
        }
    }

    return std::chrono::year{year}/std::chrono::March/21;
}

// Autumnal equinox (for Japan)
std::chrono::year_month_day HolidayDatabase::autumnal_equinox(int year) {
    struct Rule { int from, to; int mod4_check; int day_if_match, day_otherwise; };
    static constexpr Rule rules[] = {
        {1900, 1919, 0, 23, 24},
        {1920, 1947, 0, 23, 24},  // Also mod4==1 gives 23
        {1948, 1979, 3, 24, 23},
        {1980, 2011, -1, 23, 23},
        {2012, 2043, 0, 22, 23},
        {2044, 2075, 0, 22, 23},  // Also mod4==1 gives 22
        {2076, 2099, 3, 23, 22},
    };

    for (const auto& r : rules) {
        if (year >= r.from && year <= r.to) {
            int day = (r.mod4_check >= 0 && year % 4 == r.mod4_check) ? r.day_if_match : r.day_otherwise;
            return std::chrono::year{year}/std::chrono::September/std::chrono::day{static_cast<unsigned>(day)};
        }
    }

    return std::chrono::year{year}/std::chrono::September/23;
}

std::chrono::year_month_day HolidayDatabase::first_weekday_of_month(int year, int month, int weekday) {
    auto first = std::chrono::year{year}/std::chrono::month{static_cast<unsigned>(month)}/1;
    auto wd = std::chrono::weekday{std::chrono::sys_days{first}};
    int target_wd = weekday;  // 0=Su, 1=Mo, ...
    int current_wd = wd.c_encoding();
    int diff = (target_wd - current_wd + 7) % 7;

    auto result = std::chrono::sys_days{first} + std::chrono::days{diff};
    return std::chrono::year_month_day{result};
}

std::chrono::year_month_day HolidayDatabase::last_weekday_of_month(int year, int month, int weekday) {
    auto last_day = std::chrono::year_month_day_last{
        std::chrono::year{year},
        std::chrono::month_day_last{std::chrono::month{static_cast<unsigned>(month)}}
    };
    auto wd = std::chrono::weekday{std::chrono::sys_days{last_day}};
    int target_wd = weekday;
    int current_wd = wd.c_encoding();
    int diff = (current_wd - target_wd + 7) % 7;

    auto result = std::chrono::sys_days{last_day} - std::chrono::days{diff};
    return std::chrono::year_month_day{result};
}

}  // namespace opening_hours
