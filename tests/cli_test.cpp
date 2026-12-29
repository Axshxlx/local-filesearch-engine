#include "cli.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;

using Paths = std::vector<fs::path>;
using PageList = std::vector<int>;

// Set by CMake to the absolute path of tests/fixtures.
const fs::path kFixtures = FIXTURE_DIR;

void write_file(const fs::path& path, const std::string& bytes) {
    std::ofstream(path, std::ios::binary) << bytes;
}

// One row of the results table.
struct Row {
    std::string file;
    PageList pages;  // as printed, best first
};

// Reads the result rows out of what search() printed, in order. The header
// and messages such as "No results" are not rows. Column widths do not matter.
std::vector<Row> rows_in(const std::string& output) {
    // rank, score, "3, 1, 2", file
    static const std::regex row(R"(\s*\d+\s+\d+\.\d+\s+(\d+(?:, \d+)*)\s+(.+))");

    std::vector<Row> rows;
    std::istringstream lines(output);
    std::string line;
    while (std::getline(lines, line)) {
        std::smatch match;
        if (!std::regex_match(line, match, row)) continue;

        Row found{match[2], {}};
        std::istringstream pages(match[1]);
        std::string page;
        while (std::getline(pages, page, ',')) found.pages.push_back(std::stoi(page));
        rows.push_back(found);
    }
    return rows;
}

std::string search_output(const Index& index, const std::string& query, const fs::path& root) {
    std::ostringstream out;
    search(index, query, root, out);
    return out.str();
}

std::string session_output(const Index& index, const fs::path& root, const std::string& input) {
    std::istringstream in(input);
    std::ostringstream out;
    runSession(index, root, in, out);
    return out.str();
}

// The "search took" line that search() prints. The number varies by run.
const std::regex kSearchTime(R"(search took \d+\.\d+ ms\n)");

std::string without_time(const std::string& output) {
    return std::regex_replace(output, kSearchTime, "");
}

std::size_t times_in(const std::string& output) {
    return static_cast<std::size_t>(std::distance(
        std::sregex_iterator(output.begin(), output.end(), kSearchTime),
        std::sregex_iterator()));
}

BuildResult index_fixtures() {
    return buildIndex(getSortedPDFPaths(kFixtures));
}

// Runs every test inside its own empty temporary folder, and deletes the
// folder afterwards.
class CliTest : public ::testing::Test {
protected:
    void SetUp() override {
        std::string name = (fs::temp_directory_path() / "cli_test_XXXXXX").string();
        ASSERT_NE(mkdtemp(name.data()), nullptr);
        dir_ = name;
    }

    void TearDown() override {
        if (!dir_.empty()) fs::remove_all(dir_);
    }

    // Copies a fixture to dir_/name, creating any folders in name.
    fs::path add_fixture(const std::string& fixture, const fs::path& name) {
        const fs::path to = dir_ / name;
        fs::create_directories(to.parent_path());
        fs::copy_file(kFixtures / fixture, to);
        return to;
    }

    fs::path dir_;
};

// getSortedPDFPaths. Only names matter here, so the files can be empty.

TEST_F(CliTest, PathsAreSortedAndIncludeSubfolders) {
    fs::create_directories(dir_ / "sub" / "deeper");
    for (const char* name : {"z.pdf", "sub/c.pdf", "a.pdf", "sub/deeper/d.pdf"}) {
        write_file(dir_ / name, "");
    }

    EXPECT_EQ(getSortedPDFPaths(dir_),
              (Paths{dir_ / "a.pdf", dir_ / "sub/c.pdf", dir_ / "sub/deeper/d.pdf",
                     dir_ / "z.pdf"}));
}

TEST_F(CliTest, OnlyPdfFilesAreCollected) {
    for (const char* name : {"lower.pdf", "UPPER.PDF", "Mixed.Pdf", "notes.txt", "pdf", "old.pdf.bak"}) {
        write_file(dir_ / name, "");
    }
    fs::create_directory(dir_ / "x.pdf");
    write_file(dir_ / "x.pdf" / "readme.txt", "");

    EXPECT_EQ(getSortedPDFPaths(dir_), (Paths{dir_ / "Mixed.Pdf", dir_ / "UPPER.PDF", dir_ / "lower.pdf"}));
}

TEST_F(CliTest, EmptyFolderGivesNoPaths) {
    EXPECT_TRUE(getSortedPDFPaths(dir_).empty());
}

TEST_F(CliTest, SpacesAndApostrophesInNames) {
    fs::create_directory(dir_ / "bob's notes");
    write_file(dir_ / "bob's notes" / "week 1.pdf", "");
    write_file(dir_ / "it's here.pdf", "");

    EXPECT_EQ(getSortedPDFPaths(dir_),
              (Paths{dir_ / "bob's notes" / "week 1.pdf", dir_ / "it's here.pdf"}));
}

// buildIndex

TEST_F(CliTest, IndexesEveryFixture) {
    const BuildResult built = index_fixtures();

    EXPECT_EQ(built.indexed, 4u);
    EXPECT_EQ(built.failed, 0u);
    EXPECT_EQ(built.index.page_count(), 70u);  // 2 + 5 + 60 + 3, blank pages too
    EXPECT_EQ(built.index.page_info(0).pageNum, 1u);  // stored from 1, not 0
}

TEST_F(CliTest, CountsEveryPageIncludingBlankOnes) {
    add_fixture("blank_and_image.pdf", "a.pdf");  // 5 pages, 3 without text
    add_fixture("all_blank.pdf", "b.pdf");        // 2 pages
    write_file(dir_ / "broken.pdf", "not a pdf");  // adds no pages

    EXPECT_EQ(buildIndex(getSortedPDFPaths(dir_)).pages, 7u);
}

TEST_F(CliTest, CountsPdfsWithNoWords) {
    add_fixture("all_blank.pdf", "a.pdf");
    add_fixture("blank_and_image.pdf", "b.pdf");  // some text, so not counted
    write_file(dir_ / "broken.pdf", "not a pdf");  // failed, not "no text"

    const BuildResult built = buildIndex(getSortedPDFPaths(dir_));

    EXPECT_EQ(built.noText, 1u);
    EXPECT_EQ(built.indexed, 2u);  // a PDF with no text still counts as indexed
}

TEST_F(CliTest, BrokenPdfDoesNotStopTheBuild) {
    // broken.pdf comes first, so the valid ones are only reached if it is skipped.
    write_file(dir_ / "broken.pdf", "These are just some notes.\n");
    add_fixture("three_pages.pdf", "c.pdf");
    add_fixture("blank_and_image.pdf", "d.pdf");

    const BuildResult built = buildIndex(getSortedPDFPaths(dir_));

    EXPECT_EQ(built.failed, 1u);
    EXPECT_EQ(built.indexed, 2u);
    EXPECT_EQ(rows_in(search_output(built.index, "charlie", dir_)).size(), 2u);
}

TEST_F(CliTest, NoPathsGiveAnEmptyIndex) {
    const BuildResult built = buildIndex({});

    EXPECT_EQ(built.indexed, 0u);
    EXPECT_EQ(built.failed, 0u);
    EXPECT_EQ(built.index.page_count(), 0u);
}

// search

TEST_F(CliTest, WordOnOnePage) {
    const BuildResult built = index_fixtures();
    const std::vector<Row> rows = rows_in(search_output(built.index, "bravo", kFixtures));

    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].file, "three_pages.pdf");
    EXPECT_EQ(rows[0].pages, PageList{2});
}

TEST_F(CliTest, BlankPagesAreCounted) {
    const BuildResult built = index_fixtures();
    const std::vector<Row> rows = rows_in(search_output(built.index, "charlie", kFixtures));

    ASSERT_EQ(rows.size(), 2u);
    std::vector<std::string> files;
    for (const Row& row : rows) {
        files.push_back(row.file);
        EXPECT_EQ(row.pages, PageList{3}) << row.file;
    }
    EXPECT_NE(files[0], files[1]);
    for (const std::string& file : files) {
        EXPECT_TRUE(file == "three_pages.pdf" || file == "blank_and_image.pdf") << file;
    }
}

TEST_F(CliTest, LastPageOfALongPdf) {
    const BuildResult built = index_fixtures();
    const std::vector<Row> rows = rows_in(search_output(built.index, "page60", kFixtures));

    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].file, "sixty_pages.pdf");
    EXPECT_EQ(rows[0].pages, PageList{60});
}

TEST_F(CliTest, PdfWithBothWordsRanksFirst) {
    const BuildResult built = index_fixtures();
    const std::vector<Row> rows = rows_in(search_output(built.index, "alpha bravo", kFixtures));

    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].file, "three_pages.pdf");
    EXPECT_EQ(rows[1].file, "blank_and_image.pdf");
}

TEST_F(CliTest, QueryCaseDoesNotMatter) {
    const BuildResult built = index_fixtures();
    const std::string lower = search_output(built.index, "alpha", kFixtures);

    ASSERT_FALSE(rows_in(lower).empty());  // so two failures cannot match
    EXPECT_EQ(without_time(search_output(built.index, "ALPHA", kFixtures)),
              without_time(lower));
}

TEST_F(CliTest, MessagesWhenThereIsNothingToShow) {
    const BuildResult built = index_fixtures();

    EXPECT_EQ(without_time(search_output(built.index, "zulu", kFixtures)), "No results\n");
    EXPECT_EQ(search_output(built.index, "???", kFixtures), "no tokens in query\n");
}

TEST_F(CliTest, PathsAreShownRelativeToRoot) {
    add_fixture("three_pages.pdf", "sub/notes.pdf");
    const BuildResult built = buildIndex(getSortedPDFPaths(dir_));
    const std::vector<Row> rows = rows_in(search_output(built.index, "bravo", dir_));

    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].file, "sub/notes.pdf");
}

TEST_F(CliTest, LongPathsAreShortened) {
    const std::string folder(40, 'a');
    add_fixture("three_pages.pdf", fs::path(folder) / folder / "notes.pdf");
    const BuildResult built = buildIndex(getSortedPDFPaths(dir_));
    const std::vector<Row> rows = rows_in(search_output(built.index, "bravo", dir_));

    ASSERT_EQ(rows.size(), 1u);
    const std::string& shown = rows[0].file;
    EXPECT_TRUE(shown.starts_with("...")) << shown;
    EXPECT_TRUE(shown.ends_with("notes.pdf")) << shown;
    EXPECT_LT(shown.size(), (fs::path(folder) / folder / "notes.pdf").string().size());
}

// Timing. Only that times are recorded and printed, never how long they are.

TEST_F(CliTest, BuildTimesAreRecorded) {
    const BuildResult built = index_fixtures();
    const auto zero = std::chrono::steady_clock::duration::zero();

    EXPECT_GT(built.extractTime, zero);
    EXPECT_GT(built.textTime, zero);
    EXPECT_GT(built.indexTime, zero);
    EXPECT_GE(built.buildTime, built.extractTime + built.textTime + built.indexTime);
}

TEST_F(CliTest, BuildTimesPrintOnOneLine) {
    std::ostringstream out;
    printBuildTimes(index_fixtures(), out);

    static const std::regex line(
        R"(extract \d+\.\d+ s, text \d+\.\d+ s, index \d+\.\d+ s, build \d+\.\d+ s\n)");
    EXPECT_TRUE(std::regex_match(out.str(), line)) << out.str();
}

TEST_F(CliTest, EachSearchPrintsItsTime) {
    const BuildResult built = index_fixtures();

    // One with results and one without. "???" and the blank line never search.
    const std::string output = session_output(built.index, kFixtures, "bravo\nzulu\n???\n\n:q\n");
    EXPECT_EQ(times_in(output), 2u) << output;
}

// runSession. A loop that never ends is caught by the timeout set in CMake.

TEST_F(CliTest, QuitCommandEndsTheSession) {
    const BuildResult built = index_fixtures();

    // One prompt, and nothing from the query after ":q".
    EXPECT_EQ(session_output(built.index, kFixtures, ":q\nalpha\n"), "> ");
}

TEST_F(CliTest, EndOfInputEndsTheSession) {
    const BuildResult built = index_fixtures();

    EXPECT_EQ(session_output(built.index, kFixtures, ""), "> ");

    // The last line has no newline, but it is still run.
    const std::vector<Row> rows = rows_in(session_output(built.index, kFixtures, "bravo"));
    ASSERT_EQ(rows.size(), 1u);
    EXPECT_EQ(rows[0].file, "three_pages.pdf");
}

TEST_F(CliTest, EmptyLineOnlyPromptsAgain) {
    const BuildResult built = index_fixtures();

    EXPECT_EQ(session_output(built.index, kFixtures, "\n:q\n"), "> > ");
}

TEST_F(CliTest, TwoQueriesInOneSession) {
    const BuildResult built = index_fixtures();
    const std::string output = session_output(built.index, kFixtures, "bravo\npage60\n:q\n");
    const std::vector<Row> rows = rows_in(output);

    ASSERT_EQ(rows.size(), 2u) << output;
    EXPECT_EQ(rows[0].file, "three_pages.pdf");
    EXPECT_EQ(rows[1].file, "sixty_pages.pdf");
}

}  // namespace
