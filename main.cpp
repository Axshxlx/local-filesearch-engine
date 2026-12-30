#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>
#include "cli.hpp"

int main(int argc, char* argv[]) {
    const char* const usage = "usage: filesearch [--ignore[=FILE]] FOLDER\n";

    std::optional<std::string> ignoreFlag;  // "" for a bare --ignore
    const char* folder = nullptr;
    for (int i = 1; i < argc; i++) {
        const std::string_view arg = argv[i];
        if (arg == "--ignore" && !ignoreFlag) {
            ignoreFlag = "";
        } else if (arg.starts_with("--ignore=") && arg.size() > 9 && !ignoreFlag) {
            ignoreFlag = arg.substr(9);
        } else if (!arg.starts_with("--") && folder == nullptr) {
            folder = argv[i];
        } else {
            std::cerr << usage;
            return 1;
        }
    }
    if (folder == nullptr) {
        std::cerr << usage;
        return 1;
    }

    // A folder that can't be looked at, such as an empty automount, sets ec.
    std::error_code ec;
    if (!std::filesystem::is_directory(folder, ec)) {
        if (ec) {
            std::cerr << folder << ": " << ec.message() << '\n';
        } else {
            std::cerr << "not a folder: " << folder << '\n';
        }
        return 1;
    }

    const IgnoreChoice choice = chooseIgnoreFile(ignoreFlag, folder);
    if (!choice.error.empty()) {
        std::cerr << choice.error << '\n';
        return 1;
    }

    std::vector<IgnoreRule> rules;
    if (choice.file) {
        std::cout << "Using ignore file: " << choice.file->string() << '\n';
        IgnoreParse parsed = parseIgnoreFile(*choice.file);
        if (!parsed.error.empty()) {
            std::cerr << parsed.error << '\n';
            return 1;
        }
        rules = std::move(parsed.rules);
    } else {
        std::cout << "No ignore file used\n";
    }

    const CollectResult collected = getSortedPDFPaths(folder, rules);
    if (!collected.error.empty()) {
        std::cerr << collected.error << '\n';
        return 1;
    }
    if (choice.file && choice.warnUnused) printUnusedRules(rules, *choice.file, std::cerr);

    const BuildResult built = buildIndex(collected.paths);
    std::cout << built.indexed << " indexed, " << built.pages << " pages, "
              << built.failed << " failed, " << built.noText << " with no text\n";
    printBuildTimes(built, std::cout);

    runSession(built.index, folder, std::cin, std::cout);
    return 0;
}
