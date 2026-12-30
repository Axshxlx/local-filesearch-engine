#include <algorithm>
#include "extract_pages.hpp"
#include "tokenizer.hpp"
#include "rank.hpp"
#include <string_view>
#include "cli.hpp"
#include <cctype>
#include <iomanip>
#include <system_error>

/* Helpers used only by this file. */
namespace {

/**
 * Says whether a failure to look at
 * one entry can be passed over: a
 * link that leads nowhere or in a
 * circle, or something we have no
 * permission to see. Anything else,
 * such as a drive that stopped
 * answering, ends the walk.
 * @param ec the error
 * @returns true if the walk can go on
 */
bool canSkip(const std::error_code& ec){
    return ec == std::errc::no_such_file_or_directory
        || ec == std::errc::too_many_symbolic_link_levels
        || ec == std::errc::permission_denied;
}

/** @returns a failed walk, naming the path and the reason */
CollectResult walkFailed(const std::filesystem::path& path, const std::error_code& ec){
    return CollectResult{{}, path.string() + ": " + ec.message()};
}

}  // namespace

IgnoreChoice chooseIgnoreFile(const std::optional<std::string>& flag,
                              const std::filesystem::path& root){
    IgnoreChoice choice;

    /* Anything with the name counts, even a folder or a
    broken link, so that parsing reports the problem
    instead of the file being passed over. If the check
    itself fails, that is reported too. */
    const auto present = [&choice](const std::filesystem::path& file){
        std::error_code ec;
        const auto type = std::filesystem::symlink_status(file, ec).type();
        if(type == std::filesystem::file_type::none){
            choice.error = "cannot check for " + file.string() + ": " + ec.message();
            return false;
        }
        return type != std::filesystem::file_type::not_found;
    };

    if(flag && !flag->empty()){
        choice.file = *flag; // relative to the current directory
    }
    else if(present(root / ".filesearchignore")){
        choice.file = root / ".filesearchignore";
    }
    else if(flag && choice.error.empty()){
        if(present(root / ".gitignore")){
            choice.file = root / ".gitignore";
        }
        else if(choice.error.empty()){
            choice.error = "--ignore: no .filesearchignore or .gitignore in " + root.string();
        }
    }

    if(choice.file) choice.warnUnused = choice.file->filename() != ".gitignore";
    return choice;
}

void printUnusedRules(const std::vector<IgnoreRule>& rules, const std::filesystem::path& file,
                      std::ostream& out){
    for(const IgnoreRule& rule : rules){
        if(rule.used) continue;
        out << "warning: " << file.string() << " line " << rule.line
            << " matches nothing: " << rule.text << '\n';
    }
}

CollectResult getSortedPDFPaths(const std::filesystem::path& start){
    std::vector<IgnoreRule> noRules;
    return getSortedPDFPaths(start, noRules);
}

CollectResult getSortedPDFPaths(const std::filesystem::path& start,
                                std::vector<IgnoreRule>& rules){
    /* The walk below skips folders we may not read, and
    would do that to start itself, giving an empty list.
    So open start without that option first. */
    std::error_code ec;
    std::filesystem::directory_iterator(start, ec);
    if(ec) return walkFailed(start, ec);

    std::filesystem::recursive_directory_iterator it(
        start, std::filesystem::directory_options::skip_permission_denied, ec);
    if(ec) return walkFailed(start, ec);

    CollectResult result;
    std::filesystem::path reading = start; // the folder to blame if moving on fails

    /* increment() instead of ++, which would throw. */
    for(; it != std::filesystem::recursive_directory_iterator(); it.increment(ec)){
        const auto& entry = *it;
        reading = entry.path().parent_path();

        /* As in git, a link to a folder is not a folder. The
        walk does not follow it either. */
        std::error_code entryError;
        const bool isLink = entry.is_symlink(entryError);
        if(entryError && !canSkip(entryError)) return walkFailed(entry.path(), entryError);
        const bool isFolder = !isLink && entry.is_directory(entryError);
        if(entryError && !canSkip(entryError)) return walkFailed(entry.path(), entryError);

        // Hidden folders are skipped whatever the rules say.
        const bool hidden = isFolder && entry.path().filename().string().starts_with('.');

        if(hidden || isIgnored(rules, entry.path().lexically_relative(start), isFolder)){
            if(isFolder) it.disable_recursion_pending(); // never go inside
            continue;
        }
        if(isFolder) reading = entry.path(); // it is opened next

        auto file_extension = entry.path().extension().string();
        for(char& c : file_extension) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if(file_extension != ".pdf") continue;

        const bool isFile = entry.is_regular_file(entryError);
        if(entryError && !canSkip(entryError)) return walkFailed(entry.path(), entryError);
        if(isFile) result.paths.push_back(entry.path());
    }
    if(ec) return walkFailed(reading, ec); // never hand back part of the list

    std::sort(result.paths.begin(), result.paths.end());
    return result;
}

BuildResult buildIndex(const std::vector<std::filesystem::path>& sortedPaths){
    using Clock = std::chrono::steady_clock;
    const auto buildStart = Clock::now();
    BuildResult metadata;
    for(const std::filesystem::path& filepath : sortedPaths){
        const auto extractStart = Clock::now();
        const auto pages = page_extractor(filepath);
        metadata.extractTime += Clock::now() - extractStart;
        // if pages is not valid, then print an error for this PDF
        if(!pages){
            std::cerr << "Could not read " << filepath.c_str() << '\n';
            metadata.failed++; // page could not be indexed
            continue; // try the next page
        }
        // tokenize each page, and add it to the index
        bool hasWords = false;
        for(std::size_t pageNum = 0; pageNum < (*pages).size(); pageNum++){
            const auto textStart = Clock::now();
            std::vector<std::string> tokens = tokenize((*pages)[pageNum]);
            const auto indexStart = Clock::now();
            if(!tokens.empty()) hasWords = true;
            metadata.index.add_page(filepath,pageNum+1,tokens);
            metadata.textTime += indexStart - textStart;
            metadata.indexTime += Clock::now() - indexStart;
        }
        metadata.pages += pages->size();
        if(!hasWords) metadata.noText++; // no search can find this PDF
        metadata.indexed++; // note that a page was successfully indexed
    }
    metadata.buildTime = Clock::now() - buildStart;
    return metadata;
}

void printBuildTimes(const BuildResult& built, std::ostream& out){
    using Seconds = std::chrono::duration<double>;
    out << std::fixed << std::setprecision(3)
        << "extract " << Seconds(built.extractTime).count() << " s, "
        << "text " << Seconds(built.textTime).count() << " s, "
        << "index " << Seconds(built.indexTime).count() << " s, "
        << "build " << Seconds(built.buildTime).count() << " s\n";
}

void runSession(const Index& index, const std::filesystem::path& root, std::istream& in, std::ostream& out){
    std:: string line; // holds the command entered by the user
    while(true){
        out << "> " << std::flush; // set up the prompt, which displays "> *your prompt*"
        if(!std::getline(in,line)) break;
        if(line==":q") break;
        if(line.empty()) continue;
        search(index,line,root,out);       
    }
}

std::string formatPages(const std::vector<PageScore>& vec){
    std::string pages;
    for(std::size_t i = 0; i < vec.size(); i++){
        pages += std::to_string(vec[i].pageNum);
        if(i + 1 < vec.size()) pages += ", ";
    }
    return pages;
}

std::string shortenPath(const std::string& path, std::size_t maxWidth){
    if(path.size() <= maxWidth) return path;

    std::size_t cut = path.size() - (maxWidth - 3); // leave room for "..."
    const std::size_t slash = path.find('/', cut);
    if(slash != std::string::npos) cut = slash; // cut at a folder, not mid-name
    return "..." + path.substr(cut);
}

void search(const Index& index, const std::string& query,
            const std::filesystem::path& root, std::ostream& out){
    constexpr std::size_t maxPathWidth = 50;

    // Timed from here to the end of ranking, so printing is left out.
    const auto searchStart = std::chrono::steady_clock::now();
    std::vector<std::string> tokenized_query = tokenize(query);
    if(tokenized_query.empty()){
        out << "no tokens in query" << '\n';
        return;
    }

    std::vector<Result> results = compileResults(tokenized_query, index);
    const std::chrono::duration<double, std::milli> searchTime =
        std::chrono::steady_clock::now() - searchStart;

    out << std::fixed << std::setprecision(2);

    if(results.empty()){
        out << "No results\n";
        out << "search took " << std::setprecision(3) << searchTime.count() << " ms\n";
        return;
    }

    out << std::left;
    out << std::setw(4) << "#" << std::setw(8) << "Score"
        << std::setw(18) << "Pages" << "File\n";

    for(std::size_t rank = 0; rank < results.size(); rank++){
        const auto& result = results[rank];
        const std::string relative =
            std::filesystem::path(result.file).lexically_relative(root).string();

        out << std::setw(4) << rank + 1
            << std::setw(8) << result.score
            << std::setw(18) << formatPages(result.pages)
            << shortenPath(relative, maxPathWidth) << '\n';
    }
    out << "search took " << std::setprecision(3) << searchTime.count() << " ms\n";
}