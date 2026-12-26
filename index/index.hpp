#pragma once
#include <cstddef>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

/** Summary of one page. Stored in page_table and used by rank. */
struct PageInfo{
    std::size_t pdfID; 
    std::size_t pageNum;    // page number inside the PDF, starting at 1
    std::size_t tokenCount;
};

/** Occurrences of one term on one page. */
struct Posting{
    std::size_t pageID;                 // slot in page_table
    std::vector<std::size_t> positions; // indices into that page's tokens
};

/** Inverted index over pages. No file access and no scoring. */
class Index{
public:
    /**
     * Adds one page.
     * Blank pages are kept,
     * with a token count of 0.
     * 
     * @param file path of the PDF to add
     * @param pageNum page number (within the PDF)
     * to be added
     * @param tokens the list of tokens
     * the PDF contains, in occurring order.
     * 
     * @return the new page's ID
     */
    std::size_t add_page(const std::filesystem::path& file, std::size_t pageNum,
                         const std::vector<std::string>& tokens);

    /**
     * Fetches data contained in vocabulary
     * for term.
     * @param term a string whose occurrence data
     * we are interested in
     * @return the term's postings in 
     * page ID order, or nullptr if the term
     * is not indexed. 
     * Valid until the next add_page.
     */
    const std::vector<Posting>* postings(const std::string& term) const;

    /**
     * @param pageID must be less than page_count()
     * @return that page's info. Valid until the next add_page.
     */
    const PageInfo& page_info(std::size_t pageID) const;

    /**
     * Returns the
     * filepath associated
     * with the inputted pdfID.
     * @param pdfID the pdfID
     * whose filepath is returned.
     * @returns filepath corresponding
     * to pdfID.
     */
    const std::filesystem::path& get_filepath(std::size_t pdfID) const;


    /** @return the number of pages added */
    std::size_t page_count() const;

    /** @return average tokens per page, or 0 if there are no pages */
    double average_page_length() const;

private:
    std::unordered_map<std::string, std::vector<Posting>> vocabulary;
    std::vector<PageInfo> page_table;
    std::vector<std::filesystem::path> paths; // maps PDF ID (index) to filepath
    std::unordered_map<std::filesystem::path, std::size_t> pdfIDs; // stores PDF path -> PDF IDs
    std::size_t page_totalTokenCount = 0; // across all pages
};