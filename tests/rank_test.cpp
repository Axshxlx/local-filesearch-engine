#include <gtest/gtest.h>
#include "rank.hpp"

// Builds the three tiny pages; both tests below use it
Index makeTinyIndex() {
    Index index;
    
    // PDF 0, page 1: heap heap tree node
    index.add_page("pdf0.pdf", 1u, {"heap", "heap", "tree", "node"});
    // PDF 0, page 2: heap stack
    index.add_page("pdf0.pdf", 2u, {"heap", "stack"});
    // PDF 1, page 1: graph edge node path tree queue
    index.add_page("pdf1.pdf", 1u, {"graph", "edge", "node", "path", "tree", "queue"});
    return index;
}

TEST(Rank, HeapFindsOnlyPdf0) {
    const Index index = makeTinyIndex();                 // build
    const auto results = compileResults({"heap"}, index); // run

    ASSERT_EQ(results.size(), 1u);                       // check
    EXPECT_NEAR(results[0].score, 1.2371, 0.001);
    ASSERT_EQ(results[0].pages.size(), 2u);
    EXPECT_EQ(results[0].pages[0].pageNum, 1);
    EXPECT_EQ(results[0].pages[1].pageNum, 2);
    EXPECT_EQ(results[0].file, "pdf0.pdf");
}

TEST(Rank, GraphFindsOnlyPdf1){
    const Index index = makeTinyIndex();
    const auto results = compileResults({"graph"},index);

    ASSERT_EQ(results.size(), 1u);
    EXPECT_NEAR(results[0].score,0.8143, 0.001);
    ASSERT_EQ(results[0].pages.size(),1u);
    EXPECT_EQ(results[0].pages[0].pageNum, 1);
    EXPECT_EQ(results[0].file, "pdf1.pdf");
}

TEST(Rank, ZebraGivesEmptyResult){
    const Index index = makeTinyIndex();
    const auto results = compileResults({"zebra"},index);

    ASSERT_EQ(results.size(),0u);
}


TEST(Rank, OnlyThreeBestPagesCount){
    Index index;
    // Pages of equal length, so more "cache" means a higher score.
    // The best pages are mixed in with the weak ones.
    index.add_page("a.pdf", 1u, {"cache", "x", "x", "x", "x"});
    index.add_page("a.pdf", 2u, {"cache", "cache", "cache", "cache", "x"});
    index.add_page("a.pdf", 3u, {"cache", "cache", "x", "x", "x"});
    index.add_page("a.pdf", 4u, {"cache", "cache", "cache", "cache", "cache"});
    index.add_page("a.pdf", 5u, {"cache", "cache", "cache", "x", "x"});
    const auto results = compileResults({"cache"}, index);

    ASSERT_EQ(results.size(), 1u);
    const auto& pages = results[0].pages;
    ASSERT_EQ(pages.size(), 3u);
    EXPECT_EQ(pages[0].pageNum, 4u);
    EXPECT_EQ(pages[1].pageNum, 2u);
    EXPECT_EQ(pages[2].pageNum, 5u);
    // Pages 1 and 3 match too, but must add nothing to the PDF's score.
    EXPECT_NEAR(results[0].score,
                pages[0].score + pages[1].score + pages[2].score, 1e-9);
}

TEST(Rank, TiedPagesGoInPageOrder){
    Index index;
    // Identical pages tie. They are added out of order, so page
    // order can't come from the order they were added in.
    index.add_page("a.pdf", 3u, {"cache"});
    index.add_page("a.pdf", 1u, {"cache"});
    index.add_page("a.pdf", 4u, {"cache"});
    index.add_page("a.pdf", 2u, {"cache"});
    const auto results = compileResults({"cache"}, index);

    ASSERT_EQ(results.size(), 1u);
    const auto& pages = results[0].pages;
    ASSERT_EQ(pages.size(), 3u);  // page 4 is the one left out
    EXPECT_EQ(pages[0].pageNum, 1u);
    EXPECT_EQ(pages[1].pageNum, 2u);
    EXPECT_EQ(pages[2].pageNum, 3u);
}

TEST(Rank, TiedPdfsPutTheLaterOneFirst){
    Index index;
    // The names are not in alphabetical order, so only the order
    // of adding explains the result.
    index.add_page("b.pdf", 1u, {"cache"});
    index.add_page("c.pdf", 1u, {"cache"});
    index.add_page("a.pdf", 1u, {"cache"});
    const auto results = compileResults({"cache"}, index);

    ASSERT_EQ(results.size(), 3u);
    EXPECT_EQ(results[0].file, "a.pdf");
    EXPECT_EQ(results[1].file, "c.pdf");
    EXPECT_EQ(results[2].file, "b.pdf");
}

TEST(Rank, RepeatedWordCountsEachTime){
    const Index index = makeTinyIndex();
    const auto once = compileResults({"heap"}, index);
    const auto twice = compileResults({"heap", "heap"}, index);

    ASSERT_EQ(once.size(), 1u);
    ASSERT_EQ(twice.size(), 1u);
    EXPECT_NEAR(twice[0].score, 2 * once[0].score, 1e-9);
}

TEST(Rank, AtMost25Pdfs){
    Index index;
    // 30 PDFs, each weaker than the one before: pdf i holds "cache"
    // 30 - i times on a page of 30 words. The strongest are added
    // first, so keeping the last 25 added would be wrong.
    for(std::size_t i = 0; i < 30; i++){
        std::vector<std::string> tokens(30, "x");
        for(std::size_t j = 0; j < 30 - i; j++) tokens[j] = "cache";
        index.add_page("pdf" + std::to_string(i) + ".pdf", 1u, tokens);
    }
    const auto results = compileResults({"cache"}, index);

    ASSERT_EQ(results.size(), 25u);
    for(std::size_t i = 0; i < results.size(); i++){
        EXPECT_EQ(results[i].file, "pdf" + std::to_string(i) + ".pdf");
    }
}

TEST(Rank, TwoWordsRankBestPdfFirst){
    const Index index = makeTinyIndex();
    const auto results = compileResults({"heap", "graph"}, index);

    // PDF 1 has the single best page (0.8143), but PDF 0 wins
    // because its two pages add up to more.
    ASSERT_EQ(results.size(), 2u);
    EXPECT_EQ(results[0].file, "pdf0.pdf");
    EXPECT_NEAR(results[0].score, 1.2371, 0.001);
    EXPECT_EQ(results[1].file, "pdf1.pdf");
    EXPECT_NEAR(results[1].score, 0.8143, 0.001);
}

TEST(Rank, NoWordsGivesEmptyResult){
    const Index index = makeTinyIndex();
    const auto results = compileResults({}, index);

    EXPECT_TRUE(results.empty());
}