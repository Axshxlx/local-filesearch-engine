#pragma once

#include <string>
#include <string_view>
#include <vector>

/**
 * Extracts the words in a page of text
 * pointed to by the input parameter, returns
 * those words as a std::vector. A word's
 * position is its index in the vector.
 * Hyphens split words, a '.' or ',' stays
 * only inside a number, and a '+' stays only
 * at the end of a word.
 *
 * @param file the std::string_view pointing
 * to the page of text we want to tokenize.
 * The words point into it, so it has to
 * outlive them.
 * @returns a std::vector<std::string_view> of
 * the words in the page of text.
 */
std::vector<std::string_view> word_extractor(const std::string_view& file);

/**
 * Cleans one word so that it can be
 * stored as a term. In this order: lowercases
 * it, removes commas (1,000 becomes 1000),
 * strips trailing apostrophes, strips a
 * trailing 's, strips leading apostrophes, and
 * turns a leading period before a number into
 * a 0 and a period (.5 becomes 0.5). Apostrophes
 * in the middle stay (don't). A lone 's is dropped.
 * @param word the word of interest, as
 * sliced out by word_extractor
 * @returns the cleaned word, or an empty
 * string if nothing is left of it
 */
std::string clean_word(const std::string_view& word);

/**
 * Cleans up a page of text before it is split
 * into words: NFKC first, then curly apostrophes
 * to plain ones (NFKC leaves those alone).
 * @param page the page of text
 * @returns the normalized page
 */
std::string normalize_page(const std::string_view& page);

/**
 * Turns a page of text into terms. Documents
 * and queries both go through this function,
 * so they follow the same rules. A term's
 * position is its index in the vector.
 * @param page the page of text
 * @returns the terms of the page, in order
 */
std::vector<std::string> tokenize(const std::string_view& page);