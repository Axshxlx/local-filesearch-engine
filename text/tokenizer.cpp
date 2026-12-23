#include "tokenizer.hpp"

#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <unicode/normalizer2.h>
#include <unicode/unistr.h>
#include <unicode/utypes.h>


/* Helpers used only by this file. The anonymous namespace gives
them internal linkage, so they cannot clash with a function of the
same name in another module. */
namespace {

/**
 * Indicates whether or not this
 * character is a digit.
 * @param c the character of interest
 * @returns true if c is one of 0 to 9
 */
bool is_digit(char c){
    return std::isdigit(static_cast<unsigned char>(c)) != 0;
}


/**
 * Indicates whether or not this
 * character is a non-separator character.
 * @param c the character of interest
 * @returns true if c is a non-separator
 * character
 */
bool is_non_separator(char c){
    return std::isalnum(static_cast<unsigned char>(c)) || c=='_' || c=='\'';
}


/**
 * Indicates whether or not the character at
 * this index ends the current word. It needs
 * the neighbors of the character because of
 * the '.' and ',' rules. The '+' rule is not here,
 * since a '+' ends the word but is still part of it.
 * @param file the page of text
 * @param index the position of the character
 * of interest in file
 * @returns true if the character at index is
 * a separator
 */
bool is_separator(const std::string_view& file, size_t index){
    if(is_non_separator(file[index])) return false;

    const bool digit_before = 0 < index && is_digit(file[index-1]);
    const bool digit_after = index+1 < file.size() && is_digit(file[index+1]);

    /* A comma stays only between two digits (1,000). clean_word
    removes it later. */
    if(file[index]==',' && digit_before && digit_after) return false;

    if(file[index]=='.' && digit_after){
        /* A digit follows this period, so it stays in the
        word if a digit comes before it (3.14) or if no
        word character comes before it (.5).
        */
        if(digit_before) return false;
        if(index == 0 || !is_non_separator(file[index-1])) return false;
    }
    return true;
}

}  // namespace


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
std::vector<std::string_view> word_extractor(const std::string_view& file){
    std::vector<std::string_view> words;
    size_t word_start = std::string_view::npos; // indicates the starting index of the current word
                        // in file, std::string_view::npos for no word currently

    for(size_t i = 0; i < file.size(); i++){
        if(file[i]=='+' && word_start != std::string_view::npos){
            /* A '+' while we're tracking a word. If the next
            character is also a '+', we keep going so that
            c++ stays whole. If it is not, this is the last '+',
            so the word ends here and includes it (that is why
            the length is one more than usual).
            */
            bool another_plus = i+1 < file.size() && file[i+1]=='+';
            if(!another_plus){
                words.push_back(file.substr(word_start, i-word_start+1));
                word_start = std::string_view::npos; // Not tracking a word anymore.
            }
        }
        else if(is_separator(file,i)){
            /* Delimiter/Separating character found.
            If we're tracking a word right now,
            get the word and its length as a
            std::string_view, add it to the list
            of words, and stop tracking this word.
            */

            if(word_start != std::string_view::npos){

                words.push_back(file.substr(word_start, i-word_start));
                word_start = std::string_view::npos; // Not tracking a word anymore.
            }
        }
        else if(word_start==std::string_view::npos){
            /*Found a tokenizable character,
            we need to note that the word-to-track
            starts at the current index.*/
            word_start=i;
        }
    }

    /* Documents can end without spaces,
    so push the currently tracked word to
    avoid losing it.*/
    if(word_start != std::string_view::npos) words.push_back(file.substr(word_start,file.size()-word_start));

    return words;
}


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
std::string clean_word(const std::string_view& word){
    std::string out;
    out.reserve(word.size()+1);

    /* Lowercase every character. The cast to
    unsigned char is needed because std::tolower
    is not defined for negative values. The only
    commas word_extractor lets through sit between
    digits, so skipping them all is safe. */
    for(char c : word){
        if(c==',') continue;
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }

    /* Trailing apostrophes are closing quotes or plural
    possessives ('quoted' becomes 'quoted, students' becomes
    students), so drop them. This has to come before the
    's rule, or 'Bob's' would end in a quote and never
    match it. A word made only of apostrophes is dropped. */
    const size_t last = out.find_last_not_of('\'');
    if(last == std::string::npos) return std::string();
    out.erase(last + 1);

    /* A trailing 's is a possessive, so drop both
    characters (Dijkstra's becomes dijkstra). This runs
    before the leading apostrophes go, so a lone 's
    (nothing but the possessive) is dropped instead of
    leaving a junk "s" term. */
    if(out.size() >= 2 && out[out.size()-2]=='\'' && out.back()=='s'){
        out.resize(out.size()-2);
    }

    /* Leading apostrophes are opening quotes ('quoted becomes
    quoted, 'Bob becomes bob). Nothing left means drop. */
    const size_t first = out.find_first_not_of('\'');
    if(first == std::string::npos) return std::string();
    out.erase(0, first);

    /* A period that starts a number gets a 0 in
    front of it, so .5 becomes 0.5. */
    if(out.size() >= 2 && out[0]=='.' && is_digit(out[1])){
        out.insert(out.begin(), '0');
    }

    return out;
}


namespace {

/**
 * Replaces the curly apostrophes (U+2018 and
 * U+2019) in this page with a plain apostrophe.
 * Both are three bytes long in UTF-8, E2 80 98
 * and E2 80 99.
 * @param page the page of text
 * @returns a copy of page with straight
 * apostrophes
 */
std::string straighten_apostrophes(const std::string_view& page){
    std::string out;
    out.reserve(page.size());

    for(size_t i = 0; i < page.size(); i++){
        /* Three bytes in a row that match a curly
        apostrophe: write one plain apostrophe and
        skip the two bytes that went with it. */
        if(i+2 < page.size() && page[i]=='\xE2' && page[i+1]=='\x80' &&
            (page[i+2]=='\x98' || page[i+2]=='\x99')){
            out.push_back('\'');
            i += 2;
        }
        else{
            out.push_back(page[i]);
        }
    }

    return out;
}


/**
 * Normalizes the page with NFKC (using ICU),
 * which turns look-alike characters into the
 * plain ones we search for. Ligatures become
 * letters (the fi ligature becomes fi), math
 * italic letters become plain letters, full
 * width digits become ASCII digits, and a
 * non-breaking space becomes a space.
 * @param page the page of text, as UTF-8
 * @returns the normalized page. If ICU fails,
 * the page is returned unchanged.
 */
std::string nfkc_normalize(const std::string_view& page){
    /* ASCII text is already normalized, and most
    pages are mostly ASCII, so skip ICU if every
    byte is below 128. */
    bool ascii_only = true;
    for(char c : page){
        if(static_cast<unsigned char>(c) >= 128){
            ascii_only = false;
            break;
        }
    }
    if(ascii_only) return std::string(page);

    UErrorCode status = U_ZERO_ERROR;
    const icu::Normalizer2* nfkc = icu::Normalizer2::getNFKCInstance(status);
    if(U_FAILURE(status)) return std::string(page);

    icu::UnicodeString source = icu::UnicodeString::fromUTF8(
        icu::StringPiece(page.data(), static_cast<int32_t>(page.size())));
    icu::UnicodeString normalized = nfkc->normalize(source, status);
    if(U_FAILURE(status)) return std::string(page);

    std::string out;
    normalized.toUTF8String(out);
    return out;
}

}  // namespace


/**
 * Cleans up a page of text before it is split
 * into words: NFKC first, then curly apostrophes
 * to plain ones (NFKC leaves those alone).
 * @param page the page of text
 * @returns the normalized page
 */
std::string normalize_page(const std::string_view& page){
    return straighten_apostrophes(nfkc_normalize(page));
}


/**
 * Turns a page of text into terms. Documents
 * and queries both go through this function,
 * so they follow the same rules. A term's
 * position is its index in the vector.
 * @param page the page of text
 * @returns the terms of the page, in order
 */
std::vector<std::string> tokenize(const std::string_view& page){
    /* The words from word_extractor are views into
    the page they were sliced from, so the normalized
    page has to stay alive until every word has been
    cleaned into a string of its own. */
    const std::string normalized = normalize_page(page);

    std::vector<std::string> terms;
    for(const std::string_view& word : word_extractor(normalized)){
        std::string term = clean_word(word);
        if(!term.empty()) terms.push_back(std::move(term));
    }

    return terms;
}