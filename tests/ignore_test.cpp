#include "ignore.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include <unistd.h>

namespace {

namespace fs = std::filesystem;

void write_file(const fs::path& path, const std::string& bytes) {
    std::ofstream(path, std::ios::binary) << bytes;
}

// Runs every test inside its own empty temporary folder, and deletes the
// folder afterwards.
class IgnoreTest : public ::testing::Test {
protected:
    void SetUp() override {
        std::string name = (fs::temp_directory_path() / "ignore_test_XXXXXX").string();
        ASSERT_NE(mkdtemp(name.data()), nullptr);
        dir_ = name;
    }

    void TearDown() override {
        if (!dir_.empty()) fs::remove_all(dir_);
    }

    IgnoreParse parse(const std::string& text) {
        write_file(dir_ / "rules", text);
        return parseIgnoreFile(dir_ / "rules");
    }

    fs::path dir_;
};

// Parsing

TEST_F(IgnoreTest, SkipsBlankLinesAndComments) {
    const IgnoreParse parsed = parse("# a comment\n\n   \nold\r\n\\#real\nlast");

    ASSERT_TRUE(parsed.error.empty()) << parsed.error;
    ASSERT_EQ(parsed.rules.size(), 3u);
    EXPECT_EQ(parsed.rules[0].text, "old");  // the \r is gone
    EXPECT_EQ(parsed.rules[0].line, 4u);
    EXPECT_EQ(parsed.rules[1].text, "\\#real");
    EXPECT_EQ(parsed.rules[2].text, "last");  // no newline at the end
}

TEST_F(IgnoreTest, ByteOrderMarkIsNotPartOfARule) {
    IgnoreParse parsed = parse("\xEF\xBB\xBF" "old\n");

    EXPECT_TRUE(isIgnored(parsed.rules, "old", false));
}

TEST_F(IgnoreTest, ReportsEachKindOfBadFile) {
    const auto error_of = [](const fs::path& file) {
        const IgnoreParse parsed = parseIgnoreFile(file);
        EXPECT_TRUE(parsed.rules.empty());
        return parsed.error;
    };

    EXPECT_NE(error_of(dir_ / "nope").find("does not exist"), std::string::npos);
    EXPECT_NE(error_of(dir_).find("not a regular file"), std::string::npos);

    write_file(dir_ / "binary", std::string("old\n\0x\n", 7));
    EXPECT_NE(error_of(dir_ / "binary").find("NUL"), std::string::npos);
}

TEST_F(IgnoreTest, ReportsAnUnreadableFile) {
    if (geteuid() == 0) GTEST_SKIP() << "root can read every file";

    write_file(dir_ / "locked", "old\n");
    fs::permissions(dir_ / "locked", fs::perms::none);

    EXPECT_NE(parseIgnoreFile(dir_ / "locked").error.find("cannot be read"), std::string::npos);
}

// Matching. The comparison with git below covers far more patterns.

TEST_F(IgnoreTest, NamesSlashesAndNegation) {
    IgnoreParse parsed = parse("old/\n/top\n*.tmp\n!keep.tmp\n");
    auto& rules = parsed.rules;

    EXPECT_TRUE(isIgnored(rules, "a/old", true));
    EXPECT_FALSE(isIgnored(rules, "a/old", false));
    EXPECT_TRUE(isIgnored(rules, "top", false));
    EXPECT_FALSE(isIgnored(rules, "a/top", false));
    EXPECT_TRUE(isIgnored(rules, "a/x.tmp", false));
    EXPECT_FALSE(isIgnored(rules, "a/keep.tmp", false));
    EXPECT_TRUE(isIgnored(rules, "old/keep.tmp", false));  // its folder is ignored
}

TEST_F(IgnoreTest, MarksEveryRuleThatMatched) {
    IgnoreParse parsed = parse("*.pdf\na.pdf\nnothing\n");
    isIgnored(parsed.rules, "a.pdf", false);

    EXPECT_TRUE(parsed.rules[0].used);  // overridden by the next, but it matched
    EXPECT_TRUE(parsed.rules[1].used);
    EXPECT_FALSE(parsed.rules[2].used);
}

// Comparison with git

// One ignore file, and the tree to try it on. A path ending in / is a folder.
struct Case {
    std::string rules;
    std::vector<std::string> paths;
};

const std::vector<Case> kCases = {
    // Names, and names tied to the top folder
    {"Important\n", {"Important", "sub/Important", "deep/Important/f", "important", "Importantx"}},
    {"Important/\n", {"Important/f", "sub/Important/f", "file/Important"}},
    {"/Important/\n", {"Important/f", "sub/Important/f"}},
    {"/Important/\n", {"Important"}},  // a file, not a folder
    {"a/b\n", {"a/b", "x/a/b", "a/c"}},
    // **
    {"a/**/b\n", {"a/b", "a/x/b", "a/x/y/b", "b", "x/a/b", "a/xb"}},
    {"**/b\n", {"b", "x/b", "x/y/b", "xb"}},
    {"a/**\n", {"a/x", "a/y/z", "x/a/y"}},
    {"a/**\n", {"a"}},
    {"a**b\n", {"ab", "axxb", "x/ab", "a/b", "a/x/b"}},
    {"x/a**b\n", {"x/ab", "x/axb", "x/a/b"}},
    {"a**/b\n", {"a/b", "ax/b", "a/x/b", "ax/y/b"}},
    {"a/b**\n", {"a/b", "a/bc", "a/b2/c"}},
    {"**\n", {"a", "b/c"}},
    {"**/\n", {"a", "b/c"}},
    {"a/**/\n", {"a/f", "a/d/f"}},
    {"***/b\n", {"b", "x/y/b"}},
    // * ? and ranges
    {"*.pdf\n!keep.pdf\n", {"a.pdf", "keep.pdf", "sub/keep.pdf", "sub/b.pdf", "a.PDF"}},
    {"?.txt\n", {"a.txt", "ab.txt", ".txt"}},
    {"a/*\n", {"a/b", "a/.hidden", "a/c/d"}},
    {"a?b\n", {"axb", "a/b"}},
    {"[a-c].txt\n", {"b.txt", "d.txt"}},
    {"[!a]*\n", {"apple", "banana", "a/b", "c/a"}},
    {"[^a]*\n", {"apple", "banana"}},
    {"[[:digit:]]*\n", {"1a", "a1"}},
    {"[]a].x\n", {"].x", "a.x", "b.x"}},
    {"a[\n", {"a[", "a"}},
    {"a\\\n", {"a", "a\\"}},
    // Negation
    {"old/\n!old/keep.pdf\n", {"old/keep.pdf", "old/x.pdf"}},
    {"old/*\n!old/keep.pdf\n", {"old/keep.pdf", "old/x.pdf"}},
    {"*\n!*/\n!*.pdf\n", {"a.pdf", "a.txt", "d/b.pdf", "d/b.txt"}},
    {"!a\na\n", {"a"}},
    {"a\n!a\n", {"a"}},
    {"/*\n!/a\n/a/*\n!/a/b\n", {"a/b/f", "a/c", "d"}},
    // Backslashes and odd names
    {"\\[FA25\\]\n", {"[FA25]", "F", "A"}},
    {"[FA25]\n", {"[FA25]", "F", "A", "2", "x"}},
    {"\\!bang\n\\#hash\n", {"!bang", "#hash", "bang"}},
    {"a\\*b\n", {"a*b", "axb"}},
    {"a\\/b\n", {"a/b"}},
    {"my notes\n", {"my notes", "my", "sub/my notes"}},
    {"trail   \n", {"trail", "trail "}},
    {"trail\\ \n", {"trail ", "trail"}},
    {"trail\\  \n", {"trail ", "trail  "}},
    {" lead\n", {" lead", "lead"}},
    {"tab\t\n", {"tab", "tab\t"}},
    {"win\r\n", {"win"}},
    {"caf?\n", {"cafe", "caf\xC3\xA9"}},
    {"caf??\n", {"caf\xC3\xA9"}},
    // Slashes in odd places
    {"**\\/x\n", {"x", "d/x", "d/e/x"}},
    {"[a/]\n", {"a", "b"}},          // a / inside [ ] does not split
    {"[/[^b]\n", {"a", "b/a"}},
    {"x/[/a]b\n", {"x/ab", "x/a/b"}},
    {"/\n", {"a"}},
    {"a//b\n", {"a/b"}},
    {"# nothing\n\n!\n", {"a", "#"}},
};

// Gives git a repository of its own, with every outside ignore setting off.
class GitComparisonTest : public IgnoreTest {
protected:
    void SetUp() override {
        IgnoreTest::SetUp();
        // Variables such as GIT_DIR would point git somewhere else.
        std::vector<std::string> inherited;
        for (char** entry = environ; *entry != nullptr; entry++) {
            const std::string variable = *entry;
            if (variable.starts_with("GIT_")) {
                inherited.push_back(variable.substr(0, variable.find('=')));
            }
        }
        for (const std::string& name : inherited) unsetenv(name.c_str());
        setenv("GIT_CONFIG_GLOBAL", "/dev/null", 1);
        setenv("GIT_CONFIG_NOSYSTEM", "1", 1);
    }

    // The paths git ignores, out of those given.
    std::set<std::string> ignored_by_git(const fs::path& repo,
                                         const std::set<std::string>& paths) {
        std::string input;
        for (const std::string& path : paths) input += path + '\0';
        write_file(dir_ / "in", input);

        const std::string command = "git -C '" + repo.string() +
            "' -c core.excludesFile=/dev/null check-ignore --no-index -z --stdin < '" +
            (dir_ / "in").string() + "' > '" + (dir_ / "out").string() + "'";
        const int status = std::system(command.c_str());
        // 0: something is ignored. 1: nothing is.
        EXPECT_TRUE(WIFEXITED(status) && WEXITSTATUS(status) <= 1) << command;

        std::set<std::string> ignored;
        std::ifstream out(dir_ / "out", std::ios::binary);
        std::string path;
        while (std::getline(out, path, '\0')) ignored.insert(path);
        return ignored;
    }
};

TEST_F(GitComparisonTest, AgreesWithCheckIgnore) {
    ASSERT_EQ(std::system("git --version > /dev/null"), 0) << "this test needs git";

    std::size_t total = 0;
    std::size_t total_ignored = 0;
    for (std::size_t i = 0; i < kCases.size(); i++) {
        const Case& c = kCases[i];
        SCOPED_TRACE("rules: " + ::testing::PrintToString(c.rules));

        const fs::path repo = dir_ / ("repo" + std::to_string(i));
        const std::string init = "git init -q --template= '" + repo.string() + "'";
        ASSERT_EQ(std::system(init.c_str()), 0);

        // Build the tree, and check every parent folder as well.
        std::set<std::string> paths;
        for (std::string path : c.paths) {
            const bool folder = path.ends_with('/');
            if (folder) path.pop_back();
            fs::create_directories((repo / path).parent_path());
            if (folder) fs::create_directories(repo / path);
            else write_file(repo / path, "");
            for (fs::path p = path; !p.empty(); p = p.parent_path()) paths.insert(p.string());
        }
        write_file(repo / ".gitignore", c.rules);

        IgnoreParse parsed = parseIgnoreFile(repo / ".gitignore");
        ASSERT_TRUE(parsed.error.empty()) << parsed.error;
        const std::set<std::string> git = ignored_by_git(repo, paths);

        for (const std::string& path : paths) {
            const bool ours = isIgnored(parsed.rules, path, fs::is_directory(repo / path));
            EXPECT_EQ(ours, git.count(path) == 1)
                << "path: " << ::testing::PrintToString(path) << ", git says "
                << (git.count(path) == 1 ? "ignored" : "kept");
        }
        total += paths.size();
        total_ignored += git.size();
    }
    // Guards against a broken setup where git ignores nothing, or everything.
    EXPECT_GT(total_ignored, 0u);
    EXPECT_LT(total_ignored, total);
}

}  // namespace
