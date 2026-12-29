#include <filesystem>
#include <iostream>
#include "cli.hpp"

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "usage: filesearch FOLDER\n";
        return 1;
    }

    if (!std::filesystem::is_directory(argv[1])) {
        std::cerr << "not a folder: " << argv[1] << '\n';
        return 1;
    }

    const BuildResult built = buildIndex(getSortedPDFPaths(argv[1]));
    std::cout << built.indexed << " indexed, " << built.pages << " pages, "
              << built.failed << " failed, " << built.noText << " with no text\n";
    printBuildTimes(built, std::cout);

    runSession(built.index, argv[1], std::cin, std::cout);
    return 0;
}