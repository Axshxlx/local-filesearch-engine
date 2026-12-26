#include "index.hpp"

std::size_t Index::add_page(const std::filesystem::path& file, std::size_t pageNum,
                            const std::vector<std::string>& tokens){
    /* IDs are slots in page_table, so the new page's ID
    is the slot that push_back is about to fill. */
    const std::size_t pageID = page_table.size();
    auto [it, inserted] = pdfIDs.try_emplace(file, paths.size());
    if(inserted) paths.push_back(file);
    page_table.push_back(PageInfo{it->second, pageNum, tokens.size()});
    page_totalTokenCount += tokens.size();

    for(std::size_t position = 0; position < tokens.size(); position++){
        /* [] inserts an empty list if the term is new, which
        is what we want here. The & avoids a copy, so we edit
        the list inside the map. */
        std::vector<Posting>& list = vocabulary[tokens[position]];

        /* Pages are added in ID order, so if this term was
        already seen on this page, its Posting is the last one.
        Otherwise, start a new Posting. empty() is checked first
        because back() on an empty vector is undefined. */
        if(list.empty() || list.back().pageID != pageID){
            list.push_back(Posting{pageID, {}});
        }
        list.back().positions.push_back(position);
    }

    return pageID;
}


const std::vector<Posting>* Index::postings(const std::string& term) const{
    /* find() instead of [], so that looking up an unknown
    term never adds it to the vocabulary. */
    const auto it = vocabulary.find(term);
    if(it == vocabulary.end()) return nullptr;
    return &it->second;
}

const std::filesystem::path& Index::get_filepath(std::size_t pdfID) const{
    return paths[pdfID];
}

const PageInfo& Index::page_info(std::size_t pageID) const{
    return page_table[pageID];
}


std::size_t Index::page_count() const{
    return page_table.size();
}


double Index::average_page_length() const{
    // Avoids 0/0 when nothing has been indexed.
    if(page_table.empty()) return 0.0;

    // The cast keeps the fraction, which integer division would drop.
    return static_cast<double>(page_totalTokenCount) / page_table.size();
}
