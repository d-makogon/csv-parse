#include <array>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

#include <csv_parser/csv_parser.hpp>

int main(int argc, char *argv[]) {
  const std::string file_name = argc > 1 ? argv[1] : CSV_COLUMN_SUMS_DATA_FILE;
  std::ifstream input(file_name);
  if (!input) {
    throw std::runtime_error("Could not open " + file_name);
  }

  using Parser = csv_parser::CSVParser<double, double, double>;
  Parser parser(input, 1);
  std::array<double, 3> sums{};

  for (const auto &[apples, oranges, pears] : parser) {
    sums[0] += apples;
    sums[1] += oranges;
    sums[2] += pears;
  }

  std::cout << std::fixed << std::setprecision(0);
  std::cout << "apples: " << sums[0] << '\n';
  std::cout << "oranges: " << sums[1] << '\n';
  std::cout << "pears: " << sums[2] << '\n';
  return 0;
}
