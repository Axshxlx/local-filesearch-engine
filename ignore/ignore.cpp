#include "ignore.hpp"

#include <fnmatch.h>

#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

/* Helpers used only by this file. */
namespace {

/**
 * Removes the spaces at the end of
 * a line, as git does. A space with
 * a backslash before it stays, along
 * with everything in front of it.
 * @param line the line to trim
 */
void trimTrailingSpaces(std::string& line){
    std::size_t end = 0; // one past the last character to keep
    for(std::size_t i = 0; i < line.size(); i++){
        if(line[i] == '\\' && i + 1 < line.size()){
            i++; // the escaped character is kept, even if it is a space
            end = i + 1;
        }
        else if(line[i] != ' '){
            end = i + 1;
        }
    }
    line.resize(end);
}

/**
 * Finds the ] that closes a set
 * such as [a-z].
 * @param pattern the pattern
 * @param open where the [ is
 * @returns where the ] is, or npos
 * if the set is never closed
 */
std::size_t findSetEnd(const std::string& pattern, std::size_t open){
    std::size_t i = open + 1;
    if(i < pattern.size() && (pattern[i] == '!' || pattern[i] == '^')) i++;
    if(i < pattern.size() && pattern[i] == ']') i++; // a leading ] is literal

    while(i < pattern.size()){
        if(pattern[i] == ']') return i;
        if(pattern[i] == '\\'){
            i += 2;
        }
        else if(pattern.compare(i, 2, "[:") == 0 && pattern.find(":]", i + 2) != std::string::npos){
            i = pattern.find(":]", i + 2) + 2; // a class such as [:digit:]
        }
        else{
            i++;
        }
    }
    return std::string::npos;
}

/** @return true if the part is ** (or more stars) on its own */
bool isDoubleStar(const std::string& part){
    return part.size() >= 2 && part.find_first_not_of('*') == std::string::npos;
}

/**
 * Splits a pattern at each '/', but
 * not inside a [ ] set. An escaped
 * '/' still separates, and loses its
 * backslash.
 * @param pattern the pattern
 * @returns the parts, in order, or
 * nothing if the pattern is broken:
 * git never matches an unclosed [ or
 * a lone backslash at the end, but
 * fnmatch() would take them as plain
 * characters.
 */
std::vector<std::string> splitPattern(const std::string& pattern){
    std::vector<std::string> parts(1);
    for(std::size_t i = 0; i < pattern.size(); i++){
        if(pattern[i] == '\\'){
            if(i + 1 == pattern.size()) return {};
            if(pattern[i+1] != '/'){
                parts.back() += pattern[i];
                parts.back() += pattern[i+1];
                i++;
            }
            /* As in git, ** before an escaped '/' needs at
            least one folder, so add a part that takes one. */
            else if(isDoubleStar(parts.back())){
                parts.emplace_back("*");
            }
        }
        else if(pattern[i] == '['){
            const std::size_t end = findSetEnd(pattern, i);
            if(end == std::string::npos) return {};
            parts.back() += pattern.substr(i, end - i + 1);
            i = end;
        }
        else if(pattern[i] == '/'){
            parts.emplace_back();
        }
        else{
            parts.back() += pattern[i];
        }
    }
    return parts;
}

/**
 * Matches the parts of an anchored
 * pattern against the parts of a
 * path. A ** part stands for any
 * number of folders, and at the end
 * of a pattern for everything inside.
 * @param pattern the pattern's parts
 * @param p the pattern part to match next
 * @param path the path's parts
 * @param s the path part to match next
 * @param length how many parts of path
 * are being matched
 * @returns true if the rest matches
 */
bool matchParts(const std::vector<std::string>& pattern, std::size_t p,
                const std::vector<std::string>& path, std::size_t s, std::size_t length){
    if(p == pattern.size()) return s == length;

    if(isDoubleStar(pattern[p])){
        if(p + 1 == pattern.size()) return s < length;
        for(std::size_t next = s; next < length; next++){
            if(matchParts(pattern, p + 1, path, next, length)) return true;
        }
        return false;
    }

    if(s == length || fnmatch(pattern[p].c_str(), path[s].c_str(), 0) != 0) return false;
    return matchParts(pattern, p + 1, path, s + 1, length);
}

/**
 * Turns one line into a rule.
 * @param line the line, already
 * trimmed, and not a comment
 * @param number its line number
 * @returns the rule
 */
IgnoreRule makeRule(const std::string& line, std::size_t number){
    IgnoreRule rule;
    rule.text = line;
    rule.line = number;

    std::string pattern = line;
    if(!pattern.empty() && pattern.front() == '!'){
        rule.negated = true;
        pattern.erase(0, 1);
    }
    if(!pattern.empty() && pattern.back() == '/'){
        rule.foldersOnly = true;
        pattern.pop_back();
    }
    /* A '/' anywhere else ties the rule to the searched
    folder. A leading one only does that, so drop it. */
    rule.anchored = pattern.find('/') != std::string::npos;
    if(!pattern.empty() && pattern.front() == '/') pattern.erase(0, 1);

    rule.parts = splitPattern(pattern); // none if broken, so it matches nothing
    return rule;
}

}  // namespace


IgnoreParse parseIgnoreFile(const std::filesystem::path& file){
    IgnoreParse parsed;
    const std::string name = "ignore file " + file.string();

    std::error_code ec;
    const auto status = std::filesystem::status(file, ec);
    if(status.type() == std::filesystem::file_type::not_found){
        parsed.error = name + " does not exist";
        return parsed;
    }
    if(ec){
        parsed.error = name + " cannot be read: " + ec.message();
        return parsed;
    }
    if(!std::filesystem::is_regular_file(status)){
        parsed.error = name + " is not a regular file";
        return parsed;
    }

    std::ifstream in(file, std::ios::binary);
    if(!in){
        parsed.error = name + " cannot be read";
        return parsed;
    }
    std::string contents{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if(in.bad()){
        parsed.error = name + " cannot be read";
        return parsed;
    }
    if(contents.find('\0') != std::string::npos){
        parsed.error = name + " contains NUL bytes";
        return parsed;
    }

    /* Some editors start a file with a byte order mark,
    which is not part of the first rule. */
    if(contents.starts_with("\xEF\xBB\xBF")) contents.erase(0, 3);

    std::size_t start = 0;
    for(std::size_t number = 1; start < contents.size(); number++){
        std::size_t end = contents.find('\n', start);
        if(end == std::string::npos) end = contents.size();
        std::string line = contents.substr(start, end - start);
        start = end + 1;

        if(!line.empty() && line.back() == '\r') line.pop_back();
        trimTrailingSpaces(line);
        if(line.empty() || line.front() == '#') continue;

        parsed.rules.push_back(makeRule(line, number));
    }
    return parsed;
}


bool isIgnored(std::vector<IgnoreRule>& rules, const std::filesystem::path& relativePath,
               bool isFolder){
    std::vector<std::string> path;
    for(const auto& part : relativePath) path.push_back(part.string());

    /* Check each parent folder before the path itself, so
    that nothing inside an ignored folder comes back. */
    for(std::size_t length = 1; length <= path.size(); length++){
        const bool folder = length < path.size() || isFolder;
        bool ignored = false;

        /* Every rule is checked, so the last match wins
        and each matching rule is marked as used. */
        for(IgnoreRule& rule : rules){
            if(rule.parts.empty() || (rule.foldersOnly && !folder)) continue;

            const bool matches = rule.anchored
                ? matchParts(rule.parts, 0, path, 0, length)
                : fnmatch(rule.parts[0].c_str(), path[length-1].c_str(), 0) == 0;
            if(!matches) continue;

            rule.used = true;
            ignored = !rule.negated;
        }

        if(ignored) return true;
    }
    return false;
}
