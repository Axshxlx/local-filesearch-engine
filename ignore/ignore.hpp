#pragma once
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

/** One rule of an ignore file. */
struct IgnoreRule{
    std::string text;               // the line as written, for warnings
    std::size_t line = 0;           // line number in the file, starting at 1
    std::vector<std::string> parts; // the pattern, split at each '/'
    bool negated = false;           // started with !, so it re-includes
    bool foldersOnly = false;       // ended with /
    bool anchored = false;          // tied to the searched folder
    bool used = false;              // has matched at least one path
};

/**
 * What parsing an ignore
 * file gave: its rules, or
 * the reason it could not
 * be used.
 */
struct IgnoreParse{
    std::vector<IgnoreRule> rules;
    std::string error;              // empty if the file was parsed
};

/**
 * Reads an ignore file, written
 * in the .gitignore pattern
 * syntax.
 *
 * @param file the ignore file
 * @returns the rules in file
 * order, or an error if the file
 * is missing, not a regular file,
 * unreadable, or contains NUL
 * bytes.
 */
IgnoreParse parseIgnoreFile(const std::filesystem::path& file);

/**
 * Says whether the rules ignore
 * a path, as git would. The last
 * matching rule wins, and nothing
 * inside an ignored folder can be
 * re-included.
 *
 * @param rules the rules, in file
 * order. Each one that matches is
 * marked as used.
 * @param relativePath the path,
 * relative to the searched folder
 * @param isFolder whether the path
 * is a folder
 * @returns true if it is ignored
 */
bool isIgnored(std::vector<IgnoreRule>& rules, const std::filesystem::path& relativePath,
               bool isFolder);
