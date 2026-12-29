#pragma once
#include <filesystem>
#include <vector>
#include <chrono>
#include "index.hpp"
#include <cstddef>
#include <string>  
#include <istream>
#include <ostream>

/**
 * Bundles an index based
 * on a text corpus and
 * indicates how many PDFs
 * in said corpus were
 * successfully indexed,
 * and how many failed.
 * Also counts the pages and
 * the PDFs with no text, and
 * holds how long the build
 * took.
 */
struct BuildResult{
    Index index;
    std::size_t failed = 0;
    std::size_t indexed = 0;
    std::size_t pages = 0;      // in the indexed PDFs, blank ones included
    std::size_t noText = 0;     // indexed PDFs with no words on any page

    // Running totals over every PDF, failed ones included.
    std::chrono::steady_clock::duration extractTime{};
    std::chrono::steady_clock::duration textTime{};
    std::chrono::steady_clock::duration indexTime{};
    std::chrono::steady_clock::duration buildTime{};    // all of buildIndex
};




/** Given the start
 * directory for the
 * program, finds the
 * PDFs in the directory
 * and any in subdirectories
 * of start, and returns
 * a sorted list of PDF paths
 * to make sure that different
 * runs of the tool on the same
 * directory don't assign PDFs
 * differing pdfIDs.
 * 
 * @param start the directory in
 * which the tool starts and
 * explores the subdirectories of
 * 
 * @return a sorted list of filepaths
 * to PDFs in the start directory
 * and its subdirectories
 */
std::vector<std::filesystem::path> getSortedPDFPaths(const std::filesystem::path& start);

/** Builds the index given the
 * filepaths of PDFs of interest.
 * @param sortedPaths the sorted
 * PDF filepaths for which the
 * index is to be built
 * @return a BuildResult struct
 * containing an Index object
 * and the number of failed
 * and successfully indexed PDFs,
 * with the build times.
 */
BuildResult buildIndex(const std::vector<std::filesystem::path>& sortedPaths);

/** Prints the build times on
 * one line, in seconds.
 * @param built the result of
 * buildIndex
 * @param out the stream to
 * print to
 */
void printBuildTimes(const BuildResult& built, std::ostream& out);

/** Polls for user input, and runs
 * a search on that input unless
 * special commands like
 * :q (quit) are provided.
 * @param index the index associated
 * with this query
 * @param in the input stream that
 * user input is read from
 * @param out the output stream
 * that displays program
 * output
 * @param root the directory
 * specified by the --dir flag,
 * it is only included here to
 * pass to search().
 * @
 * @returns void.
 */
void runSession(const Index& index, const std::filesystem::path& root, std::istream& in, std::ostream& out);

/** Runs a search based on the query
 * provided by the user.
 * 
 * @param index the index
 * associated with the query.
 * @param query the keywords
 * that the user wants to search
 * for
 * @param the filepath acting
 * as the search root
 * @param out the text stream
 * to which the ranked results
 * and other output are printed,
 * followed by the time spent
 * tokenizing the query and
 * ranking
 * 
 * @returns void.
 */
void search(const Index& index, const std::string& query,const std::filesystem::path& root, std::ostream& out);



