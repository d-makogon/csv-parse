#include <gtest/gtest.h>

#include <sstream>
#include <string>
#include <string_view>

#include <csv_parser/csv_parser.hpp>

using csv_parser::BasicCSVParser;
using csv_parser::BasicCSVParsingException;
using csv_parser::BasicCSVRowParser;
using csv_parser::CSVParser;
using csv_parser::CSVParsingException;
using csv_parser::CSVRowParser;

template <typename... Args> using CharCSVParser = CSVParser<Args...>;

TEST(CSVParserTest, ParsesSimpleCSV) {
  std::istringstream stream("2,3,str,c,1\n"
                            "1,2.15,str,5,0\n");
  CharCSVParser<int, double, std::string, char, bool> parser(stream);

  std::size_t row = 0;
  for (const auto &tuple : parser) {
    if (row == 0) {
      EXPECT_EQ(std::get<0>(tuple), 2);
      EXPECT_DOUBLE_EQ(std::get<1>(tuple), 3);
      EXPECT_EQ(std::get<2>(tuple), "str");
      EXPECT_EQ(std::get<3>(tuple), 'c');
      EXPECT_TRUE(std::get<4>(tuple));
    } else if (row == 1) {
      EXPECT_EQ(std::get<0>(tuple), 1);
      EXPECT_DOUBLE_EQ(std::get<1>(tuple), 2.15);
      EXPECT_EQ(std::get<2>(tuple), "str");
      EXPECT_EQ(std::get<3>(tuple), '5');
      EXPECT_FALSE(std::get<4>(tuple));
    }

    ++row;
  }

  EXPECT_EQ(row, 2);
}

TEST(CSVParserTest, ParsesBasicIStream) {
  std::wistringstream stream(L"7,wide value");
  BasicCSVParser<wchar_t, std::char_traits<wchar_t>, int, std::wstring> parser(stream);

  const auto iterator = parser.begin();
  ASSERT_NE(iterator, parser.end());
  EXPECT_EQ(std::get<0>(*iterator), 7);
  EXPECT_EQ(std::get<1>(*iterator), L"wide value");
}

TEST(CSVParsingExceptionTest, PreservesWideSourceWithoutConvertingIt) {
  std::wistringstream stream(L"\u041f\u0440\u0438\u0432\u0435\u0442,1");
  BasicCSVParser<wchar_t, std::char_traits<wchar_t>, int, int> parser(stream);

  try {
    parser.begin();
    FAIL() << "Expected a parsing exception";
  } catch (const BasicCSVParsingException<wchar_t, std::char_traits<wchar_t>> &error) {
    EXPECT_EQ(error.source_line(), L"\u041f\u0440\u0438\u0432\u0435\u0442,1");
    EXPECT_EQ(error.code(), CSVParsingException::Code::InvalidValue);
    EXPECT_EQ(error.line_number(), 1U);
    EXPECT_EQ(error.error_position(), 1U);
    EXPECT_STREQ(error.what(),
                 "Error: Line 1, Column 1: Couldn't parse value (expected type: int)");
  }
}

TEST(CSVRowParserTest, ParsesPreSplitRows) {
  CSVRowParser<int, double, std::string> parser;
  const std::string_view line = "7,2.5,Ada";

  const auto tuple = parser.parse(line, 12);

  EXPECT_EQ(std::get<0>(tuple), 7);
  EXPECT_DOUBLE_EQ(std::get<1>(tuple), 2.5);
  EXPECT_EQ(std::get<2>(tuple), "Ada");
}

TEST(CSVParserTest, IteratorDistinguishesDifferentStreams) {
  std::istringstream first_stream("1");
  std::istringstream second_stream("1");
  CharCSVParser<int> first_parser(first_stream);
  CharCSVParser<int> second_parser(second_stream);

  EXPECT_NE(first_parser.begin(), second_parser.begin());
}

TEST(CSVParserTest, IteratorCopyBecomesUnequalAfterAdvancement) {
  std::istringstream stream("1\n2\n");
  CharCSVParser<int> parser(stream);

  auto iterator = parser.begin();
  const auto copy = iterator;
  EXPECT_EQ(iterator, copy);

  ++iterator;
  EXPECT_NE(iterator, copy);
}

TEST(CSVParserTest, IteratorDistinguishesDifferentPositionsInOneStream) {
  std::istringstream stream("1\n2\n");
  CharCSVParser<int> parser(stream);

  const auto first = parser.begin();
  const auto second = parser.begin();

  EXPECT_NE(first, second);
}

TEST(CSVParserTest, ParsesEmptyStreams) {
  std::istringstream empty_tuple_stream("");
  CharCSVParser<> empty_tuple_parser(empty_tuple_stream);
  EXPECT_NO_THROW(for (const auto &tuple : empty_tuple_parser) { (void)tuple; });

  std::istringstream typed_stream("");
  CharCSVParser<int, char> typed_parser(typed_stream);
  EXPECT_NO_THROW(for (const auto &tuple : typed_parser) { (void)tuple; });
}

TEST(CSVParserTest, ParsesEscapedValues) {
  std::istringstream stream(R"("Free trip to A,B","5.89","  Special rate ""1.79""")");
  CharCSVParser<std::string, double, std::string> parser(stream);

  for (const auto &tuple : parser) {
    EXPECT_EQ(std::get<0>(tuple), R"(Free trip to A,B)");
    EXPECT_DOUBLE_EQ(std::get<1>(tuple), 5.89);
    EXPECT_EQ(std::get<2>(tuple), R"(  Special rate "1.79")");
  }
}

TEST(CSVParserTest, RejectsUnterminatedQuotedFields) {
  std::istringstream stream(R"("incomplete,1)");
  CharCSVParser<std::string, int> parser(stream);

  EXPECT_THROW(parser.begin(), CSVParsingException);
}

TEST(CSVParserTest, RejectsCharactersAfterClosingQuotes) {
  std::istringstream stream(R"("value"x,1)");
  CharCSVParser<std::string, int> parser(stream);

  EXPECT_THROW(parser.begin(), CSVParsingException);
}

TEST(CSVParserTest, SkipsInitialLines) {
  std::istringstream stream("name,score\nAlice,2");
  CharCSVParser<std::string, int> parser(stream, 1);

  for (const auto &tuple : parser) {
    EXPECT_EQ(std::get<0>(tuple), "Alice");
    EXPECT_EQ(std::get<1>(tuple), 2);
  }
}

TEST(CSVParserTest, AcceptsCustomDelimiters) {
  std::istringstream stream("1|2.15|string1$2|3|string2");
  CharCSVParser<int, double, std::string> parser(stream, 0, '$', '|');

  std::size_t row = 0;
  for (const auto &tuple : parser) {
    if (row == 0) {
      EXPECT_EQ(std::get<0>(tuple), 1);
      EXPECT_DOUBLE_EQ(std::get<1>(tuple), 2.15);
      EXPECT_EQ(std::get<2>(tuple), "string1");
    } else if (row == 1) {
      EXPECT_EQ(std::get<0>(tuple), 2);
      EXPECT_DOUBLE_EQ(std::get<1>(tuple), 3);
      EXPECT_EQ(std::get<2>(tuple), "string2");
    }

    ++row;
  }

  EXPECT_EQ(row, 2);
}

TEST(CSVParserTest, AcceptsCustomEscapeSymbol) {
  std::istringstream stream(R"(string1, $string with , and $$escape symbol$$ $)");
  CharCSVParser<std::string, std::string> parser(stream, 0, '\n', ',', '$');

  for (const auto &tuple : parser) {
    EXPECT_EQ(std::get<0>(tuple), "string1");
    EXPECT_EQ(std::get<1>(tuple), R"( string with , and $escape symbol$ )");
  }
}

TEST(CSVParserTest, ParsesEscapedValuesWithCustomDelimiters) {
  std::istringstream stream(R"(1|"string with ""escape symbols"""|2.15$2|"string with |"|3)");
  CharCSVParser<int, std::string, double> parser(stream, 0, '$', '|');

  std::size_t row = 0;
  for (const auto &tuple : parser) {
    if (row == 0) {
      EXPECT_EQ(std::get<0>(tuple), 1);
      EXPECT_EQ(std::get<1>(tuple), R"(string with "escape symbols")");
      EXPECT_DOUBLE_EQ(std::get<2>(tuple), 2.15);
    } else if (row == 1) {
      EXPECT_EQ(std::get<0>(tuple), 2);
      EXPECT_EQ(std::get<1>(tuple), R"(string with |)");
      EXPECT_DOUBLE_EQ(std::get<2>(tuple), 3);
    }

    ++row;
  }

  EXPECT_EQ(row, 2);
}

TEST(CSVParserTest, ThrowsForInvalidValueTypes) {
  std::istringstream stream("2,3,str,c,1\n1,2.15,str,5,0");
  CharCSVParser<int, int, std::string, char, bool> parser(stream);

  EXPECT_ANY_THROW(for (const auto &tuple : parser) { (void)tuple; });
}

TEST(CSVParserTest, ThrowsForTooFewFields) {
  std::istringstream stream("2,3,str,c\n1,2.15,str,5");
  CharCSVParser<int, int, std::string, char, bool> parser(stream);

  EXPECT_ANY_THROW(for (const auto &tuple : parser) { (void)tuple; });
}

TEST(CSVParserTest, ThrowsForTooManyFields) {
  std::istringstream stream("2,3,str,c\n1,2.15,str,5");
  CharCSVParser<int, int, std::string> parser(stream);

  EXPECT_ANY_THROW(for (const auto &tuple : parser) { (void)tuple; });
}
