#ifndef CSV_PARSER_CSV_PARSER_HPP
#define CSV_PARSER_CSV_PARSER_HPP

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <cxxabi.h>
#include <exception>
#include <istream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

namespace csv_parser {

namespace detail {

template <typename T> std::string GetTypeName() {
  int status = 0;
  std::string type_name = typeid(T).name();
  char *demangled_name = abi::__cxa_demangle(type_name.c_str(), nullptr, nullptr, &status);

  if (status == 0) {
    type_name = demangled_name;
    std::free(demangled_name);
  }

  return type_name;
}

} // namespace detail

class CSVParsingException : public std::exception {
public:
  enum class Code {
    EmptyLine,
    FieldCountMismatch,
    InvalidValue,
    UnterminatedQuotedField,
    UnexpectedCharacterAfterClosingQuote,
  };

  CSVParsingException(Code code, std::string message, std::size_t error_position,
                      std::size_t line_number)
      : code_(code), message_(std::move(message)), error_position_(error_position),
        line_number_(line_number) {
    std::ostringstream output;
    output << "Error: Line " << line_number_ << ", Column " << error_position_ << ": " << message_;
    what_message_ = output.str();
  }

  const char *what() const noexcept override { return what_message_.c_str(); }
  Code code() const noexcept { return code_; }
  const std::string &message() const noexcept { return message_; }
  std::size_t error_position() const noexcept { return error_position_; }
  std::size_t line_number() const noexcept { return line_number_; }

private:
  Code code_;
  std::string message_;
  std::size_t error_position_;
  std::size_t line_number_;
  std::string what_message_;
};

template <typename CharT, typename Traits>
class BasicCSVParsingException : public CSVParsingException {
public:
  using string_type = std::basic_string<CharT, Traits>;
  using string_view_type = std::basic_string_view<CharT, Traits>;

  BasicCSVParsingException(Code code, std::string message, string_view_type source_line,
                           std::size_t error_position, std::size_t line_number)
      : CSVParsingException(code, std::move(message), error_position, line_number),
        source_line_(source_line.empty() ? string_type{}
                                         : string_type(source_line.data(), source_line.size())) {}

  const string_type &source_line() const noexcept { return source_line_; }

private:
  string_type source_line_;
};

template <typename CharT, typename Traits, typename... Args> class BasicCSVReader {
public:
  using istream_type = std::basic_istream<CharT, Traits>;
  using string_type = std::basic_string<CharT, Traits>;
  using string_view_type = std::basic_string_view<CharT, Traits>;
  using exception_type = BasicCSVParsingException<CharT, Traits>;

  explicit BasicCSVReader(CharT line_delimiter = CharT{'\n'}, CharT value_delimiter = CharT{','},
                          CharT escape_character = CharT{'"'})
      : line_delimiter_(line_delimiter), value_delimiter_(value_delimiter),
        escape_character_(escape_character) {}

  bool ReadIntoTuple(istream_type &input, std::tuple<Args...> &tuple) {
    if (!std::getline(input, line_storage_, line_delimiter_)) {
      return false;
    }
    ParseLine(string_view_type(line_storage_.data(), line_storage_.size()), tuple);
    return true;
  }

  void ParseLine(string_view_type line, std::tuple<Args...> &tuple) {
    line_ = line;
    ++lines_read_;
    ParseCurrentLine(tuple, std::index_sequence_for<Args...>{});
  }

  void ParseLine(string_view_type line, std::tuple<Args...> &tuple, std::size_t line_number) {
    line_ = line;
    lines_read_ = line_number;
    ParseCurrentLine(tuple, std::index_sequence_for<Args...>{});
  }

  bool SkipLine(istream_type &input) {
    if (!std::getline(input, line_storage_, line_delimiter_)) {
      return false;
    }
    ++lines_read_;
    return true;
  }

private:
  enum class CSVState {
    UnescapedField,
    EscapedField,
    EscapedEscape,
  };

  exception_type MakeException(CSVParsingException::Code code, std::string message,
                               std::size_t error_position) const {
    return exception_type(code, std::move(message), line_, error_position, lines_read_);
  }

  void SplitIntoStrings() {
    CSVState state = CSVState::UnescapedField;
    line_fields_.clear();
    const auto expected_field_count =
        static_cast<std::size_t>(std::count(line_.begin(), line_.end(), value_delimiter_)) + 1;
    line_fields_.reserve(expected_field_count);
    delimiter_positions_.reserve(expected_field_count);
    line_fields_.emplace_back();
    delimiter_positions_.clear();

    std::size_t field_index = 0;
    std::size_t current_position = 0;
    for (const CharT character : line_) {
      switch (state) {
      case CSVState::UnescapedField:
        if (character == value_delimiter_) {
          line_fields_.emplace_back();
          delimiter_positions_.push_back(current_position);
          ++field_index;
        } else if (character == escape_character_) {
          state = CSVState::EscapedField;
        } else {
          line_fields_[field_index].push_back(character);
        }
        break;
      case CSVState::EscapedField:
        if (character == escape_character_) {
          state = CSVState::EscapedEscape;
        } else {
          line_fields_[field_index].push_back(character);
        }
        break;
      case CSVState::EscapedEscape:
        if (character == value_delimiter_) {
          line_fields_.emplace_back();
          delimiter_positions_.push_back(current_position);
          ++field_index;
          state = CSVState::UnescapedField;
        } else if (character == escape_character_) {
          line_fields_[field_index].push_back(escape_character_);
          state = CSVState::EscapedField;
        } else {
          throw MakeException(CSVParsingException::Code::UnexpectedCharacterAfterClosingQuote,
                              "Unexpected character after closing quote", current_position + 1);
        }
        break;
      }

      ++current_position;
    }

    if (state == CSVState::EscapedField) {
      throw MakeException(CSVParsingException::Code::UnterminatedQuotedField,
                          "Unterminated quoted field", current_position + 1);
    }

    delimiter_positions_.push_back(current_position);
  }

  template <std::size_t... Indices>
  void ParseCurrentLine(std::tuple<Args...> &tuple, std::index_sequence<Indices...>) {
    current_value_position_ = 0;
    current_field_index_ = 0;

    if (line_.empty()) {
      throw MakeException(CSVParsingException::Code::EmptyLine, "Line was empty",
                          current_value_position_ + 1);
    }

    SplitIntoStrings();
    if (line_fields_.size() != sizeof...(Args)) {
      std::ostringstream message;
      message << "Expected " << sizeof...(Args) << " fields, found " << line_fields_.size();
      throw MakeException(CSVParsingException::Code::FieldCountMismatch, message.str(),
                          current_value_position_ + 1);
    }

    (ReadValue(std::get<Indices>(tuple)), ...);
  }

  template <typename T> void ReadValue(T &value) {
    const string_type &current_field = line_fields_[current_field_index_];
    if (!ConvertField(current_field, value)) {
      std::ostringstream message;
      message << "Couldn't parse value (expected type: " << detail::GetTypeName<T>() << ")";
      if constexpr (std::is_same_v<string_type, std::string>) {
        message << ": " << current_field;
      }
      throw MakeException(CSVParsingException::Code::InvalidValue, message.str(),
                          current_value_position_ + 1);
    }

    current_value_position_ = delimiter_positions_[current_field_index_] + 1;
    ++current_field_index_;
  }

  void ReadValue(string_type &value) {
    value = std::move(line_fields_[current_field_index_]);
    current_value_position_ = delimiter_positions_[current_field_index_] + 1;
    ++current_field_index_;
  }

  template <typename T> static bool ConvertField(const string_type &field, T &value) {
    using value_type = std::remove_cv_t<T>;
    constexpr bool can_use_from_chars =
        std::is_same_v<CharT, char> &&
        (std::is_integral_v<value_type> || std::is_floating_point_v<value_type>) &&
        !std::is_same_v<value_type, bool> && !std::is_same_v<value_type, char> &&
        !std::is_same_v<value_type, signed char> && !std::is_same_v<value_type, unsigned char>;

    if constexpr (can_use_from_chars) {
      const auto result = std::from_chars(field.data(), field.data() + field.size(), value);
      return result.ec == std::errc{} && result.ptr == field.data() + field.size();
    } else {
      std::basic_istringstream<CharT, Traits> converter(field);
      return !(converter >> value).fail() && (converter >> std::ws).eof();
    }
  }

  string_type line_storage_;
  string_view_type line_;
  const CharT line_delimiter_;
  const CharT value_delimiter_;
  const CharT escape_character_;
  std::size_t lines_read_ = 0;
  std::size_t current_value_position_ = 0;
  std::vector<string_type> line_fields_;
  std::vector<std::size_t> delimiter_positions_;
  std::size_t current_field_index_ = 0;
};

template <typename CharT, typename Traits, typename... Args> class BasicCSVRowParser {
public:
  using string_type = std::basic_string<CharT, Traits>;
  using string_view_type = std::basic_string_view<CharT, Traits>;
  using value_type = std::tuple<Args...>;

  explicit BasicCSVRowParser(CharT value_delimiter = CharT{','},
                             CharT escape_character = CharT{'"'})
      : reader_(CharT{'\n'}, value_delimiter, escape_character) {}

  value_type parse(string_view_type line) {
    value_type value;
    reader_.ParseLine(line, value);
    return value;
  }

  value_type parse(string_view_type line, std::size_t line_number) {
    value_type value;
    reader_.ParseLine(line, value, line_number);
    return value;
  }

  value_type parse(const string_type &line) {
    return parse(string_view_type(line.data(), line.size()));
  }

  value_type parse(const string_type &line, std::size_t line_number) {
    return parse(string_view_type(line.data(), line.size()), line_number);
  }

private:
  BasicCSVReader<CharT, Traits, Args...> reader_;
};

namespace detail {

template <typename CharT, typename Traits, typename... Args> struct BasicCSVIteratorState {
  using istream_type = std::basic_istream<CharT, Traits>;

  BasicCSVIteratorState(istream_type &input, CharT line_delimiter, CharT value_delimiter,
                        CharT escape_character)
      : input(&input), reader(line_delimiter, value_delimiter, escape_character) {}

  istream_type *input;
  BasicCSVReader<CharT, Traits, Args...> reader;
  std::size_t next_position = 0;
  bool initial_lines_skipped = false;
};

} // namespace detail

template <typename CharT, typename Traits, typename... Args> class BasicCSVParser;

template <typename CharT, typename Traits, typename... Args> class BasicCSVIterator {
public:
  using iterator_category = std::input_iterator_tag;
  using value_type = std::tuple<Args...>;
  using difference_type = std::ptrdiff_t;
  using pointer = const value_type *;
  using reference = const value_type &;

  using istream_type = std::basic_istream<CharT, Traits>;

  BasicCSVIterator() = default;

  explicit BasicCSVIterator(istream_type &input, CharT line_delimiter = CharT{'\n'},
                            CharT value_delimiter = CharT{','}, CharT escape_character = CharT{'"'})
      : owned_state_(
            std::make_shared<state_type>(input, line_delimiter, value_delimiter, escape_character)),
        state_(owned_state_.get()), at_end_(false) {
    ReadNext();
  }

  BasicCSVIterator &operator++() {
    if (!at_end_) {
      ReadNext();
    }
    return *this;
  }

  BasicCSVIterator operator++(int) {
    BasicCSVIterator copy(*this);
    ++(*this);
    return copy;
  }

  reference operator*() const { return tuple_; }

  pointer operator->() const { return &tuple_; }

  bool operator==(const BasicCSVIterator &other) const {
    if (at_end_ || other.at_end_) {
      return at_end_ && other.at_end_;
    }

    return state_ == other.state_ && position_ == other.position_;
  }

  bool operator!=(const BasicCSVIterator &other) const { return !(*this == other); }

private:
  using state_type = detail::BasicCSVIteratorState<CharT, Traits, Args...>;

  explicit BasicCSVIterator(state_type &state) : state_(&state), at_end_(false) { ReadNext(); }

  void ReadNext() {
    if (state_ == nullptr || !state_->reader.ReadIntoTuple(*state_->input, tuple_)) {
      at_end_ = true;
      return;
    }

    position_ = state_->next_position++;
  }

  value_type tuple_;
  std::shared_ptr<state_type> owned_state_;
  state_type *state_ = nullptr;
  std::size_t position_ = 0;
  bool at_end_ = true;

  template <typename, typename, typename...> friend class BasicCSVParser;
};

template <typename CharT, typename Traits, typename... Args> class BasicCSVParser {
public:
  using istream_type = std::basic_istream<CharT, Traits>;
  using iterator_type = BasicCSVIterator<CharT, Traits, Args...>;
  using state_type = detail::BasicCSVIteratorState<CharT, Traits, Args...>;

  explicit BasicCSVParser(istream_type &input, std::size_t skip_lines_count = 0,
                          CharT line_delimiter = CharT{'\n'}, CharT value_delimiter = CharT{','},
                          CharT escape_character = CharT{'"'})
      : state_(input, line_delimiter, value_delimiter, escape_character),
        skip_lines_count_(skip_lines_count) {}

  BasicCSVParser(const BasicCSVParser &) = delete;
  BasicCSVParser &operator=(const BasicCSVParser &) = delete;
  BasicCSVParser(BasicCSVParser &&) = delete;
  BasicCSVParser &operator=(BasicCSVParser &&) = delete;

  iterator_type begin() const {
    if (!state_.initial_lines_skipped) {
      std::size_t skipped = 0;
      while (skipped < skip_lines_count_ && state_.reader.SkipLine(*state_.input)) {
        ++skipped;
      }
      state_.initial_lines_skipped = true;
    }

    return iterator_type(state_);
  }

  iterator_type end() const { return {}; }

private:
  mutable state_type state_;
  std::size_t skip_lines_count_;
};

template <typename... Args> using CSVParser = BasicCSVParser<char, std::char_traits<char>, Args...>;

template <typename... Args>
using CSVRowParser = BasicCSVRowParser<char, std::char_traits<char>, Args...>;

} // namespace csv_parser

#endif // CSV_PARSER_CSV_PARSER_HPP
