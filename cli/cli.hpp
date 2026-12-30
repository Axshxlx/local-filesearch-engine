#pragma once
#include <filesystem>
#include <vector>
#include <optional>
#include <chrono>
#include "index.hpp"
#include "ignore.hpp"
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




/**
 * What walking the searched folder
 * gave: its PDFs, or the reason
 * the walk failed.
 */
struct CollectResult{
    std::vector<std::filesystem::path> paths;  // empty if the walk failed
    std::string error;                         // "path: reason", empty if it worked
};

/** Which ignore file to use. */
struct IgnoreChoice{
    std::optional<std::filesystem::path> file;  // empty: no ignore file
    bool warnUnused = true;                     // false for a .gitignore
    std::string error;                          // empty if the choice worked
};

/**
 * Picks the ignore file. With no
 * flag, that is .filesearchignore
 * in root, if there is one. With
 * --ignore it is .filesearchignore
 * or else .gitignore, both in root.
 * With --ignore=FILE it is FILE.
 *
 * @param flag empty if --ignore
 * was not given, "" for --ignore,
 * and FILE for --ignore=FILE
 * @param root the searched folder
 * @returns the choice. It holds an
 * error if --ignore found neither
 * file.
 */
IgnoreChoice chooseIgnoreFile(const std::optional<std::string>& flag,
                              const std::filesystem::path& root);

/**
 * Prints a warning for each rule
 * that matched nothing.
 *
 * @param rules the rules, after
 * the walk
 * @param file the ignore file
 * they came from
 * @param out the stream to print to
 */
void printUnusedRules(const std::vector<IgnoreRule>& rules, const std::filesystem::path& file,
                      std::ostream& out);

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
 * and its subdirectories. If the
 * directory can't be opened or
 * walked through, an error and no
 * paths. Subdirectories we have no
 * permission to read are skipped.
 */
CollectResult getSortedPDFPaths(const std::filesystem::path& start);

/**
 * Follows the rules specified 
 * in the ignorefile. 
 * Gets the paths to PDFs in the
 * start directory and its
 * search directories, returning
 * them in sorted order allowing
 * the same PDF to get the same
 * pdfID across runs, and avoiding
 * that conflict for cache-based
 * runs.
 * An ignored folder
 * is never entered, and neither is
 * a hidden folder inside start.
 *
 * @param start the searched folder
 * @param rules the ignore rules.
 * Each one that matches is marked
 * as used.
 * @return the sorted PDF paths,
 * or an error, as above
 */
CollectResult getSortedPDFPaths(const std::filesystem::path& start,
                                                     std::vector<IgnoreRule>& rules);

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



