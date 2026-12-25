#include "extract_pages.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>

namespace {

namespace fs = std::filesystem;

using Pages = std::optional<std::vector<std::string>>;

// Set by CMake to the absolute path of tests/fixtures.
const fs::path kFixtures = FIXTURE_DIR;

std::string read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void write_file(const fs::path& path, const std::string& bytes) {
    std::ofstream(path, std::ios::binary) << bytes;
}

// Page text without the spaces and newlines pdftotext puts around it.
std::string trimmed(const std::string& page) {
    const auto first = page.find_first_not_of(" \n\r\t");
    if (first == std::string::npos) return "";
    return page.substr(first, page.find_last_not_of(" \n\r\t") - first + 1);
}

std::size_t count(const std::string& page, const std::string& word) {
    std::size_t found = 0;
    for (auto at = page.find(word); at != std::string::npos;
         at = page.find(word, at + word.size())) {
        found++;
    }
    return found;
}

// Runs every test inside its own empty temporary folder. Afterwards it puts
// PATH and the working directory back and deletes the folder.
class ExtractTest : public ::testing::Test {
protected:
    void SetUp() override {
        old_cwd_ = fs::current_path();
        if (const char* path = std::getenv("PATH")) old_path_ = path;

        std::string name = (fs::temp_directory_path() / "extract_test_XXXXXX").string();
        ASSERT_NE(mkdtemp(name.data()), nullptr);
        dir_ = name;
        fs::current_path(dir_);
    }

    void TearDown() override {
        setenv("PATH", old_path_.c_str(), 1);
        fs::current_path(old_cwd_);
        if (!dir_.empty()) fs::remove_all(dir_);
    }

    // Puts a shell script named pdftotext in front of the real one.
    void fake_pdftotext(const std::string& body) {
        fs::create_directory(dir_ / "bin");
        const fs::path script = dir_ / "bin" / "pdftotext";
        write_file(script, "#!/bin/sh\n" + body + "\n");
        fs::permissions(script, fs::perms::owner_all);
        setenv("PATH", ((dir_ / "bin").string() + ":" + old_path_).c_str(), 1);
    }

    fs::path dir_;

private:
    fs::path old_cwd_;
    std::string old_path_;
};

// Expects nullopt, plus a message on std::cerr saying something went wrong.
void expect_reported_failure(const fs::path& path) {
    std::ostringstream errors;
    std::streambuf* old = std::cerr.rdbuf(errors.rdbuf());
    Pages pages;
    EXPECT_NO_THROW(pages = page_extractor(path));
    std::cerr.rdbuf(old);

    EXPECT_FALSE(pages.has_value()) << "path: " << path;
    EXPECT_FALSE(errors.str().empty()) << "no error message for " << path;
}

void expect_three_pages(const fs::path& path) {
    const Pages pages = page_extractor(path);
    ASSERT_TRUE(pages.has_value()) << "path: " << path;
    ASSERT_EQ(pages->size(), 3u) << "path: " << path;
    EXPECT_EQ(trimmed((*pages)[0]), "alpha");
    EXPECT_EQ(trimmed((*pages)[1]), "bravo");
    EXPECT_EQ(trimmed((*pages)[2]), "charlie");
}

// Pages

TEST_F(ExtractTest, SplitsPagesInOrder) {
    expect_three_pages(kFixtures / "three_pages.pdf");
}

TEST_F(ExtractTest, BlankAndImagePagesKeepTheirNumbers) {
    const Pages pages = page_extractor(kFixtures / "blank_and_image.pdf");
    ASSERT_TRUE(pages.has_value());
    ASSERT_EQ(pages->size(), 5u);
    EXPECT_EQ(trimmed((*pages)[0]), "alpha");
    EXPECT_EQ((*pages)[1], "");
    EXPECT_EQ(trimmed((*pages)[2]), "charlie");
    EXPECT_EQ((*pages)[3], "");  // image only
    EXPECT_EQ((*pages)[4], "");
}

TEST_F(ExtractTest, AllBlankPdfIsNotAnError) {
    const Pages pages = page_extractor(kFixtures / "all_blank.pdf");
    ASSERT_TRUE(pages.has_value());
    EXPECT_EQ(*pages, (std::vector<std::string>{"", ""}));
}

TEST_F(ExtractTest, OutputLargerThanThePipeIsComplete) {
    const Pages pages = page_extractor(kFixtures / "sixty_pages.pdf");
    ASSERT_TRUE(pages.has_value());
    ASSERT_EQ(pages->size(), 60u);

    std::size_t bytes = 0;
    for (std::size_t i = 0; i < pages->size(); i++) {
        const std::string marker = "page" + std::to_string(i + 1) + " ";
        // 38 lines with 6 copies each.
        EXPECT_EQ(count((*pages)[i], marker), 228u) << "page " << i + 1;
        bytes += (*pages)[i].size();
    }
    // If this fails, the fixture is too small to fill a 64 KB pipe.
    EXPECT_GT(bytes, 65536u);
}

// Bad input

TEST_F(ExtractTest, MissingFile) {
    expect_reported_failure("nope.pdf");
}

TEST_F(ExtractTest, FolderNamedLikeAPdf) {
    fs::create_directory("folder.pdf");
    expect_reported_failure("folder.pdf");
}

TEST_F(ExtractTest, BrokenPdfs) {
    write_file("empty.pdf", "");
    expect_reported_failure("empty.pdf");

    write_file("not_a_pdf.pdf", "These are just some notes.\n");
    expect_reported_failure("not_a_pdf.pdf");

    const std::string good = read_file(kFixtures / "three_pages.pdf");
    ASSERT_FALSE(good.empty());
    write_file("cut_in_half.pdf", good.substr(0, good.size() / 2));
    expect_reported_failure("cut_in_half.pdf");
}

TEST_F(ExtractTest, GoodPdfStillWorksAfterABrokenOne) {
    write_file("broken.pdf", "not a pdf");
    expect_reported_failure("broken.pdf");
    expect_three_pages(kFixtures / "three_pages.pdf");
}

TEST_F(ExtractTest, PdfInsideAFolderWeCannotOpen) {
    if (geteuid() == 0) GTEST_SKIP() << "root can open every folder";

    fs::create_directory("locked");
    fs::copy_file(kFixtures / "three_pages.pdf", "locked/notes.pdf");
    fs::permissions("locked", fs::perms::none);
    expect_reported_failure("locked/notes.pdf");
    fs::permissions("locked", fs::perms::owner_all);  // so TearDown can delete it
}

// Paths

TEST_F(ExtractTest, UnusualFileNames) {
    const std::vector<std::string> names = {
        "two words.pdf",
        "it's.pdf",
        "a \"quoted\" name.pdf",
        "$(touch INJECTED).pdf",
        "a; touch INJECTED; b.pdf",
        "a & b.pdf",
        "star*.pdf",
        "-dash.pdf",
    };
    for (const std::string& name : names) {
        SCOPED_TRACE(name);
        fs::copy_file(kFixtures / "three_pages.pdf", name);
        // Relative on purpose, so "-dash.pdf" really starts with a dash.
        expect_three_pages(name);
    }
    EXPECT_FALSE(fs::exists("INJECTED")) << "a file name was run as a command";
}

// pdftotext failures

TEST_F(ExtractTest, PdftotextNotInstalled) {
    setenv("PATH", dir_.c_str(), 1);  // an empty folder
    expect_reported_failure(kFixtures / "three_pages.pdf");
}

TEST_F(ExtractTest, PartialOutputBeforeAFailureIsRejected) {
    fake_pdftotext("printf 'one\\ftwo\\f'; exit 1");
    expect_reported_failure(kFixtures / "three_pages.pdf");
}

TEST_F(ExtractTest, PdftotextKilledBySignal) {
    fake_pdftotext("printf 'one\\ftwo\\f'; kill -9 $$");
    expect_reported_failure(kFixtures / "three_pages.pdf");
}

}  // namespace
