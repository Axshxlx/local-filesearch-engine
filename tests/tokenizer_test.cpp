#include "tokenizer.hpp"

#include <gtest/gtest.h>

#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Terms = std::vector<std::string>;

// One table row: a page of text and the terms it must produce.
struct Case {
    std::string name;  // test name, letters, digits and underscores only
    std::string input;
    Terms expected;
};

void PrintTo(const Case& c, std::ostream* os) { *os << c.name; }

std::string case_name(const ::testing::TestParamInfo<Case>& info) {
    return info.param.name;
}

class TokenizeTest : public ::testing::TestWithParam<Case> {};

TEST_P(TokenizeTest, ProducesExpectedTerms) {
    const Case& c = GetParam();
    EXPECT_EQ(tokenize(c.input), c.expected) << "input: [" << c.input << "]";
}

// Instantiates the table for one rule group.
#define TOKENIZE_GROUP(group, ...)                                          \
    INSTANTIATE_TEST_SUITE_P(group, TokenizeTest,                           \
                             ::testing::ValuesIn(std::vector<Case>{__VA_ARGS__}), \
                             case_name)

// 0. Case, underscores, stop words
TOKENIZE_GROUP(Basics,
    Case{"lowercase", "CPU", {"cpu"}},
    Case{"underscore_joins", "page_table", {"page_table"}},
    Case{"stop_words_kept", "of the", {"of", "the"}});

// 1. Whitespace
TOKENIZE_GROUP(Whitespace,
    Case{"padded", "  page  table ", {"page", "table"}},
    Case{"empty", "", {}},
    Case{"only_separators", "  ---  ", {}},
    Case{"word_at_end_no_separator", "page table", {"page", "table"}},
    Case{"single_word_no_separator", "table", {"table"}},
    Case{"newline_tab_cr", "a\nb\tc\r\nd", {"a", "b", "c", "d"}});

// 2. Hyphen
TOKENIZE_GROUP(Hyphen,
    Case{"cse_hyphen_101", "CSE-101", {"cse", "101"}},
    Case{"cse_space_101", "CSE 101", {"cse", "101"}},
    Case{"b_hyphen_trees", "B-trees", {"b", "trees"}});

// 3. Period
TOKENIZE_GROUP(Period,
    Case{"decimal", "3.14", {"3.14"}},
    Case{"sentence_end_after_number", "Chapter 3.", {"chapter", "3"}},
    Case{"leading_period_number", ".5", {"0.5"}},
    Case{"leading_period_number_after_word", "see .5", {"see", "0.5"}},
    Case{"letter_then_period_number", "e.5", {"e", "5"}},
    Case{"two_periods_in_number", "3.14.5", {"3.14.5"}},
    Case{"version_like", "v1.2", {"v1.2"}},
    Case{"period_at_index_0_before_letter", ".x", {"x"}},
    Case{"period_as_last_char_after_number", "3.", {"3"}},
    Case{"period_as_last_char_after_word", "end.", {"end"}},
    Case{"period_between_words", "end.Start", {"end", "start"}});

// 4. Plus
TOKENIZE_GROUP(Plus,
    Case{"cpp", "C++", {"c++"}},
    Case{"b_plus_trees", "B+ trees", {"b+", "trees"}},
    Case{"a_plus_b_no_spaces", "a+b", {"a+", "b"}},
    Case{"three_pluses", "c+++", {"c+++"}},
    Case{"lone_plus_between_words", "a + b", {"a", "b"}},
    Case{"plus_as_last_char", "x+", {"x+"}},
    Case{"lone_plus", "+", {}});

// 5. Apostrophes
TOKENIZE_GROUP(Apostrophe,
    Case{"possessive_s", "Dijkstra's", {"dijkstra"}},
    Case{"possessive_s_upper", "DIJKSTRA'S", {"dijkstra"}},
    Case{"its_loses_s", "it's", {"it"}},
    Case{"inner_apostrophe_stays", "don't", {"don't"}},
    Case{"trailing_apostrophe_stripped", "students'", {"students"}},
    Case{"leading_apostrophe_stripped", "'tis", {"tis"}},
    Case{"quoted_ends_stripped", "'quoted'", {"quoted"}},
    Case{"quoted_possessive", "'Bob's'", {"bob"}},
    Case{"leading_quote_then_possessive", "'Bob's", {"bob"}},
    Case{"quoted_contraction_keeps_middle", "'don't'", {"don't"}},
    Case{"quoted_in_sentence", "He said 'hello' twice", {"he", "said", "hello", "twice"}},
    Case{"rock_n_roll", "rock 'n' roll", {"rock", "n", "roll"}},
    Case{"lone_apostrophe_dropped", "a ' b", {"a", "b"}},
    Case{"lone_possessive_dropped", "x 's y", {"x", "y"}},
    Case{"lone_possessive_curly_dropped", "x \u2019s y", {"x", "y"}},
    Case{"apostrophe_only_input", "'", {}},
    Case{"three_apostrophes_dropped", "'''", {}},
    Case{"curly_right_u2019", "Dijkstra\u2019s", {"dijkstra"}},
    Case{"curly_quotes_u2018_u2019", "\u2018quoted\u2019", {"quoted"}});

// 5c. Comma
TOKENIZE_GROUP(Comma,
    Case{"thousands", "1,000", {"1000"}},
    Case{"millions", "1,000,000", {"1000000"}},
    Case{"thousands_with_decimal", "1,000.5", {"1000.5"}},
    Case{"comma_then_space", "1, 000", {"1", "000"}},
    Case{"comma_between_words", "a,b", {"a", "b"}},
    Case{"letter_comma_digit", "a,5", {"a", "5"}},
    Case{"digit_comma_letter", "5,a", {"5", "a"}},
    Case{"comma_at_index_0", ",5", {"5"}},
    Case{"comma_as_last_char", "5,", {"5"}},
    Case{"list_without_spaces_joins", "1,2", {"12"}},
    Case{"comma_in_sentence", "Chapter 3, page 1,200, done", {"chapter", "3", "page", "1200", "done"}});

// 5b. NFKC and bad bytes
TOKENIZE_GROUP(Nfkc,
    Case{"fi_ligature", "\uFB01le", {"file"}},
    Case{"math_italic_value",
         "\U0001D449\U0001D44E\U0001D459\U0001D462\U0001D452", {"value"}},
    Case{"full_width_cse101",
         "\uFF23\uFF33\uFF25\uFF11\uFF10\uFF11", {"cse101"}},
    Case{"non_breaking_space_separates", "page\u00A0table", {"page", "table"}},
    Case{"invalid_utf8_lone_ff_separates", std::string("abc \xFF") + " def",
         {"abc", "def"}},
    Case{"invalid_utf8_ff_no_spaces", std::string("abc\xFF") + "def",
         {"abc", "def"}});

// 6. Combined
TOKENIZE_GROUP(Combined,
    Case{"fall_2026_cse_101",
         "Fall 2026: CSE-101, B-trees (and B+ trees)!",
         {"fall", "2026", "cse", "101", "b", "trees", "and", "b+", "trees"}});

// 7. word_extractor on its own
TEST(WordExtractor, KeepsOriginalCase) {
    const std::string input = "CSE-101";
    const auto words = word_extractor(input);
    ASSERT_EQ(words.size(), 2u);
    EXPECT_EQ(words[0], "CSE");
    EXPECT_EQ(words[1], "101");
}

TEST(WordExtractor, ViewsPointIntoInput) {
    const std::string input = "  Fall 2026: CSE-101, B+ trees!";
    const auto words = word_extractor(input);
    ASSERT_FALSE(words.empty());
    const char* begin = input.data();
    const char* end = input.data() + input.size();
    for (const std::string_view& w : words) {
        EXPECT_GE(w.data(), begin) << "view [" << w << "] starts before input";
        EXPECT_LE(w.data() + w.size(), end) << "view [" << w << "] ends after input";
    }
}

TEST(WordExtractor, ViewsMatchTheirOffsets) {
    const std::string input = "ab cd";
    const auto words = word_extractor(input);
    ASSERT_EQ(words.size(), 2u);
    EXPECT_EQ(words[0].data(), input.data());
    EXPECT_EQ(words[1].data(), input.data() + 3);
}

TEST(WordExtractor, KeepsCommaInsideNumber) {
    const std::string input = "1,000 a,b";
    const auto words = word_extractor(input);
    ASSERT_EQ(words.size(), 3u);
    EXPECT_EQ(words[0], "1,000");
    EXPECT_EQ(words[1], "a");
    EXPECT_EQ(words[2], "b");
}

TEST(WordExtractor, KeepsEdgeApostrophes) {
    const std::string input = "'quoted' students'";
    const auto words = word_extractor(input);
    ASSERT_EQ(words.size(), 2u);
    EXPECT_EQ(words[0], "'quoted'");
    EXPECT_EQ(words[1], "students'");
}

TEST(WordExtractor, EmptyInput) {
    EXPECT_TRUE(word_extractor("").empty());
}

// 8. clean_word on its own
struct CleanCase {
    std::string name;
    std::string input;
    std::string expected;
};

void PrintTo(const CleanCase& c, std::ostream* os) { *os << c.name; }

class CleanWordTest : public ::testing::TestWithParam<CleanCase> {};

TEST_P(CleanWordTest, ProducesExpectedWord) {
    const CleanCase& c = GetParam();
    EXPECT_EQ(clean_word(c.input), c.expected) << "input: [" << c.input << "]";
}

INSTANTIATE_TEST_SUITE_P(
    CleanWord, CleanWordTest,
    ::testing::ValuesIn(std::vector<CleanCase>{
        {"lone_possessive_is_empty", "'s", ""},
        {"quoted_lone_possessive_is_empty", "'s'", ""},
        {"possessive_after_leading_quote", "'Bob's", "bob"},
        {"lone_apostrophe_is_empty", "'", ""},
        {"two_apostrophes_are_empty", "''", ""},
        {"quoted_ends_stripped", "'quoted'", "quoted"},
        {"quoted_possessive", "'Bob's'", "bob"},
        {"trailing_apostrophe_stripped", "students'", "students"},
        {"comma_removed", "1,000", "1000"},
        {"comma_and_period", "1,000.50", "1000.50"},
        {"leading_period_gets_zero", ".5", "0.5"},
        {"lowercases_and_keeps_inner_apostrophe", "Don't", "don't"},
        {"empty_in_empty_out", "", ""}}),
    [](const ::testing::TestParamInfo<CleanCase>& info) { return info.param.name; });

// normalize_page on its own
TEST(NormalizePage, AsciiComesBackUnchanged) {
    const std::string page = "Hello, World! 3.14 C++ don't\n\ta-b";
    EXPECT_EQ(normalize_page(page), page);
}

TEST(NormalizePage, LigatureBecomesLetters) {
    EXPECT_EQ(normalize_page("\uFB01le"), "file");
}

TEST(NormalizePage, CurlyApostrophesBecomePlain) {
    EXPECT_EQ(normalize_page("Dijkstra\u2019s \u2018x\u2019"), "Dijkstra's 'x'");
}

// 9. Position
TEST(Position, IndexIsPosition) {
    const auto terms = tokenize("page table");
    ASSERT_EQ(terms.size(), 2u);
    EXPECT_EQ(terms[0], "page");
    EXPECT_EQ(terms[1], "table");
}

}  // namespace
