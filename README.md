# csv_parser

A C++17 header-only template CSV reader.

```cmake
add_subdirectory(csv-parse)
target_link_libraries(my_application PRIVATE csv_parser::csv_parser)
```

## Example

Parse CSV of double, int, std::string types:

```cpp
std::ifstream input(file_name);
using Parser = csv_parser::CSVParser<double, int, std::string>;
Parser parser(input, 1); // Skip the header line

for (const auto& [apples, oranges, pears] : parser) {
  ...
}
```

To parse already-separated lines, use `CSVRowParser`:

```cpp
csv_parser::CSVRowParser<int, double> row_parser;
const auto [id, value] = row_parser.parse(std::string_view{"42,3.5"});
```

`CSVParser` and `CSVRowParser` are aliases for ordinary `char`/`std::string`
input. Use `BasicCSVParser` and `BasicCSVRowParser` with another character type
or traits when needed.

Build and run the example:

```sh
cmake -S . -B build
cmake --build build --target csv_column_sums
./build/examples/column_sums/csv_column_sums
```
