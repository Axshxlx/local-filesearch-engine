#include <functional>
#include <queue>
#include <utility>
#include <unordered_map>
#include <algorithm>
#include "rank.hpp"
#include <cmath>

/* The two BM25 tuning constants, set to
common default values. k1 controls how
quickly repeats of a word stop adding to a
page's score. b controls how much a page's
length counts against it, from 0 (not at
all) to 1 (fully). */
constexpr double k1 = 1.2;
constexpr double b = 0.75;


std::vector<Result> compileResults(const std::vector<std::string>& terms, const Index& index){
    /* Scores each page and indexes the
    scores by pageID. The values come from
    reading the index module's data
    structures. A page only gets an entry if
    it holds at least one of the terms. */
    std::unordered_map<std::size_t, double> totals; // pageID -> page score

    /* Calculate each page's score and store
    it in totals. A page's score is the sum of
    what each term in terms adds to it.

    N and avgLength describe the whole index,
    so they are fetched once, before the
    loop. */
    const double N = index.page_count();
    const double avgLength = index.average_page_length();
    
    /* True if a ranks below b. A lower score
    is weaker, and between equal scores the
    later page is weaker. The tie rule keeps
    the order of totals (an unordered_map,
    so unspecified) from deciding which pages
    are kept. */
    const auto weaker = [](const PageScore& a, const PageScore& b) {
    if (a.score != b.score) return a.score < b.score;
    return a.pageNum > b.pageNum;
    };

    for (const std::string& term : terms) {
        const std::vector<Posting>* occurrences = index.postings(term);
        if (occurrences == nullptr) continue;

        /* idf (inverse document frequency):
        a word on few pages says more about a
        page than a word on most of them, so it
        is worth more. The 1 + keeps idf above
        0, even for a word on every page. */
        const double n = occurrences->size();   // pages containing this word
        const double idf = std::log(1 + (N - n + 0.5) / (n + 0.5));

        for (const Posting& occurrence : *occurrences) {
            const double f = occurrence.positions.size();   // count on this page
            const double L = index.page_info(occurrence.pageID).tokenCount;

            /* K adjusts for page length. A page
            longer than average gets a larger K,
            which lowers its score, since a long
            page is more likely to hold the word
            by chance. avgLength is above 0
            here, because a posting means that
            some page has tokens. */
            const double K = k1 * (1 - b + b * L / avgLength);

            /* Each extra occurrence adds less than
            the one before, and the fraction never
            reaches k1 + 1. [] starts a new page
            at 0. */
            totals[occurrence.pageID] += idf * (f * (k1 + 1)) / (f + K);
        }
    }
    

    /* Bundle each score into a PageScore
    struct and group them by pdfID, keeping
    only the three best pages of each PDF. */
    std::unordered_map<std::size_t, std::vector<PageScore>> best;  // pdfID -> top 3 page scores

    for (const auto& [pageID, score] : totals) {
        const PageInfo& page = index.page_info(pageID);
        std::vector<PageScore>& top = best[page.pdfID];
        const PageScore candidate{page.pageNum, score};

        /* top is sorted weakest first, so
        top.front() is the page to beat once
        three are held. */
        if (top.size() < 3) {
            top.push_back(candidate);
        } else if (weaker(top.front(), candidate)) {
            top.front() = candidate;
        }
        std::sort(top.begin(), top.end(), weaker);
    }

    /* The ranking data structure. Stores the
    25 largest PDF scores. Note that a PDF's
    score is the sum of its three best pages
    (fewer if fewer pages matched).

    It is a min-heap, so the weakest PDF kept
    is on top and is the one evicted. That
    way we never sort every matching PDF.
    Equal scores are settled by pdfID. */
    std::priority_queue<
        std::pair<double, std::size_t>,              // {PDF score, pdfID}
        std::vector<std::pair<double, std::size_t>>,
        std::greater<>> ranking;                               // smallest score on top

    for (const auto& [pdfID, top] : best) {
    double pdfScore = 0;
    for (const PageScore& page : top) pdfScore += page.score;

    ranking.push({pdfScore, pdfID});
    if (ranking.size() > 25) ranking.pop();   // evicts the weakest
    }

    std::vector<Result> results; // contains the packaged Result objects

    /* Package each PDF into a Result. The
    heap pops the weakest first, and each
    PDF's pages are stored weakest first, so
    both get reversed to be best first. */
    while (!ranking.empty()) {
        const auto currPDF = ranking.top();
        ranking.pop();
        Result currResult = {index.get_filepath(currPDF.second), currPDF.first, best[currPDF.second]};
        std::reverse(currResult.pages.begin(), currResult.pages.end());
        results.push_back(currResult);
    }
    std::reverse(results.begin(), results.end());
    return results;
}
