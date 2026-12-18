add_executable(numeric_regression_test
    numeric_regression_test.cpp
)

target_link_libraries(numeric_regression_test PRIVATE calculus)
target_include_directories(numeric_regression_test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)

add_test(NAME numeric_regression_test COMMAND numeric_regression_test)
