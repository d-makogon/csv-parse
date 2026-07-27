add_executable(csv_column_sums main.cpp)

target_link_libraries(csv_column_sums PRIVATE csv_parser::csv_parser)

target_compile_definitions(csv_column_sums PRIVATE
    CSV_COLUMN_SUMS_DATA_FILE="${CMAKE_CURRENT_SOURCE_DIR}/data.csv"
)
