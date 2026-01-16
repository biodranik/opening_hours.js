add_executable(opening_hours_tests
    test_main.cpp
    test_tokenizer.cpp
    test_parser.cpp
    test_evaluator.cpp
    test_sun_calc.cpp
    test_holidays.cpp
    test_data_driven.cpp
)

target_link_libraries(opening_hours_tests PRIVATE opening_hours)

# Add test to ctest
add_test(NAME opening_hours_tests COMMAND opening_hours_tests)
