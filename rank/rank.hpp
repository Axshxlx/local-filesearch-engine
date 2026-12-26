#pragma once
#include <cstddef>
#include <filesystem>
#include <vector>
#include <string>
#include "index.hpp"

/* Keeps reading rankings
clean in code (for the CLI).
*/
struct PageScore{
    std::size_t pageNum;
    double score;
};

struct Result{
    std::filesystem::path file;
    double score;
    std::vector<PageScore> pages;
};

/**
 * Compiles the list of 25
 * results for the CLI
 * to report to the user.
 * Interfaces with the
 * index class to access
 * page_table.
 * @param query the query provided
 * by the user (has been tokenized).
 */
std::vector<Result> compileResults(const std::vector<std::string>& query, const Index&);