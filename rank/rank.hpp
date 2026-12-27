#pragma once
#include <cstddef>
#include <filesystem>
#include <vector>
#include <string>
#include "index.hpp"


/** Score of one page inside a PDF. */
struct PageScore{
    std::size_t pageNum;    // page number inside the PDF, starting at 1
    double score;           // BM25 score of the page
};

/**
 * One ranked PDF. Keeps reading
 * rankings clean in code (for
 * the CLI).
 */
struct Result{
    std::filesystem::path file;
    double score;                   // sum of the scores in pages
    std::vector<PageScore> pages;   // at most 3, best first
};

/**
 * Compiles the list of results
 * for the CLI to report to the
 * user: up to 25 PDFs, each with
 * up to 3 of its pages.
 *
 * Pages are scored with BM25, and
 * a PDF's score is the sum of its
 * three best pages. A document may
 * have the keyword on all of its
 * pages and still not be the one
 * we want, so only the strongest
 * pages count.
 *
 * Interfaces with the Index class
 * to access postings, page_table
 * and filepaths.
 *
 * @param terms the query provided
 * by the user, already tokenized.
 * A term that is not indexed adds
 * nothing, and a repeated term is
 * counted each time it appears.
 * @param index the index to search.
 * It is only read.
 * @returns the results, best first,
 * or an empty vector if no page
 * holds any of the terms. Pages
 * with equal scores go in page
 * order, and of two PDFs with equal
 * scores, the one added to the
 * index later comes first.
 */
std::vector<Result> compileResults(const std::vector<std::string>& terms, const Index& index);