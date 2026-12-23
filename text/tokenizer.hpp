#pragma once

#include <string>
#include <string_view>
#include <vector>

// Slices one page of text into words, in page order. The words are views into the page.
std::vector<std::string_view> word_extractor(const std::string_view& file);

// Cleans one word. An empty result means the word should be dropped.
std::string clean_word(const std::string_view& word);

// Normalizes the page with NFKC, then straightens curly apostrophes.
std::string normalize_page(const std::string_view& page);

// Turns one page of text into terms, in order. A term's position is its index.
std::vector<std::string> tokenize(const std::string_view& page);