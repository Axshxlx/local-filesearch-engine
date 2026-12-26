#include "index.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <string>
#include <vector>

namespace {

using Positions = std::vector<std::size_t>;
using Tokens = std::vector<std::string>;

// Lookups

TEST(IndexTest, EmptyIndexFindsNothing) {
    const Index index;
    EXPECT_EQ(index.postings("cache"), nullptr);
}

TEST(IndexTest, UnknownTermIsNotAddedByLookingItUp) {
    Index index;
    index.add_page("a.pdf", 1, {"cache", "miss"});

    EXPECT_EQ(index.postings("cahce"), nullptr);
    // If the first lookup had inserted the term, this one would find it.
    EXPECT_EQ(index.postings("cahce"), nullptr);
}

// Postings

TEST(IndexTest, RepeatedTermOnOnePageHasOnePosting) {
    Index index;
    const std::size_t page = index.add_page("a.pdf", 1, {"cache", "miss", "cache"});

    const std::vector<Posting>* cache = index.postings("cache");
    ASSERT_NE(cache, nullptr);
    ASSERT_EQ(cache->size(), 1u);
    EXPECT_EQ((*cache)[0].pageID, page);
    EXPECT_EQ((*cache)[0].positions, (Positions{0, 2}));
}

TEST(IndexTest, TermOnTwoPagesHasPostingsInPageOrder) {
    Index index;
    const std::size_t first = index.add_page("a.pdf", 1, {"cache", "miss"});
    const std::size_t second = index.add_page("a.pdf", 2, {"the", "cache"});

    const std::vector<Posting>* cache = index.postings("cache");
    ASSERT_NE(cache, nullptr);
    ASSERT_EQ(cache->size(), 2u);
    EXPECT_EQ((*cache)[0].pageID, first);
    EXPECT_EQ((*cache)[0].positions, (Positions{0}));
    EXPECT_EQ((*cache)[1].pageID, second);
    EXPECT_EQ((*cache)[1].positions, (Positions{1}));
}

TEST(IndexTest, SamePageNumberInTwoPdfsStaysSeparate) {
    Index index;
    index.add_page("a.pdf", 1, {"cache"});
    index.add_page("b.pdf", 1, {"cache"});

    const std::vector<Posting>* cache = index.postings("cache");
    ASSERT_NE(cache, nullptr);
    ASSERT_EQ(cache->size(), 2u);
    EXPECT_NE((*cache)[0].pageID, (*cache)[1].pageID);
    // Each ID has to lead back to its own PDF.
    EXPECT_EQ(index.get_filepath(index.page_info((*cache)[0].pageID).pdfID), "a.pdf");
    EXPECT_EQ(index.get_filepath(index.page_info((*cache)[1].pageID).pdfID), "b.pdf");
}

TEST(IndexTest, OutOfOrderPagesKeepTheirPdf) {
    Index index;
    const std::size_t page1_a = index.add_page("a.pdf", 1, {"cache"});
    const std::size_t page1_b = index.add_page("b.pdf", 1, {"cache"});
    const std::size_t page2_a = index.add_page("a.pdf", 2, {"cache"});

    // add_page returns page IDs, so look up each page's PDF ID.
    const std::size_t pdf1_a = index.page_info(page1_a).pdfID;
    const std::size_t pdf1_b = index.page_info(page1_b).pdfID;
    const std::size_t pdf2_a = index.page_info(page2_a).pdfID;

    EXPECT_EQ(pdf1_a, pdf2_a);
    EXPECT_NE(pdf1_a, pdf1_b);
    EXPECT_EQ(index.get_filepath(pdf1_a), "a.pdf");
    EXPECT_EQ(index.get_filepath(pdf1_b), "b.pdf");
}

// Page table

TEST(IndexTest, PageInfoHoldsFilePageNumberAndLength) {
    Index index;
    // Page 7, so a page number mixed up with the page ID (0) is noticed.
    const std::size_t page = index.add_page("notes/a.pdf", 7, {"cache", "miss"});

    const PageInfo& info = index.page_info(page);
    EXPECT_EQ(index.get_filepath(info.pdfID), "notes/a.pdf");
    EXPECT_EQ(info.pageNum, 7u);
    EXPECT_EQ(info.tokenCount, 2u);
}

TEST(IndexTest, PageLengthCountsRepeats) {
    Index index;
    const std::size_t page = index.add_page("a.pdf", 1, {"cache", "miss", "cache"});
    EXPECT_EQ(index.page_info(page).tokenCount, 3u);
}

TEST(IndexTest, BlankPageKeepsItsPlace) {
    Index index;
    index.add_page("a.pdf", 1, {"cache"});
    const std::size_t blank = index.add_page("a.pdf", 2, Tokens{});
    index.add_page("a.pdf", 3, {"miss"});

    EXPECT_EQ(index.page_count(), 3u);
    EXPECT_EQ(index.page_info(blank).pageNum, 2u);
    EXPECT_EQ(index.page_info(blank).tokenCount, 0u);

    // Going through the term checks that the ID in its posting did not shift.
    const std::vector<Posting>* miss = index.postings("miss");
    ASSERT_NE(miss, nullptr);
    ASSERT_EQ(miss->size(), 1u);
    EXPECT_EQ(index.page_info((*miss)[0].pageID).pageNum, 3u);
}

// Average page length

TEST(IndexTest, AverageLengthOfEmptyIndexIsZero) {
    const Index index;
    // Dividing by zero pages would give nan, which equals nothing.
    EXPECT_DOUBLE_EQ(index.average_page_length(), 0.0);
}

TEST(IndexTest, AverageLengthCountsBlankPages) {
    Index index;
    index.add_page("a.pdf", 1, {"cache", "miss", "cache"});
    index.add_page("a.pdf", 2, Tokens{});
    index.add_page("a.pdf", 3, {"page", "table"});

    // Skipping the blank page would give 2.5, integer division would give 1.
    EXPECT_DOUBLE_EQ(index.average_page_length(), 5.0 / 3.0);
}

}  // namespace
