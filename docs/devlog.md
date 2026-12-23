# Dev Log

## Day 3 [ 12 / 16 / 2026 ]
**Decisions:** (items still undecided are tracked in `project-plan/milestone-1.md`)
- `unordered_map` for building the vocabulary and for exact term lookup.
- A sorted `vector` of terms plus `std::lower_bound` for prefix search.
- A trie walk that carries edit distance rows for typo tolerance (M7).
- Results ordered by edit distance first, then BM25 score, so exact matches always win.
- A heap of size $k$ for top k, instead of sorting everything.

## `unordered_map` for the vocabulary

While indexing I need term to posting list, with a lot of inserts and lookups and no need for any order. `std::unordered_map<std::string, std::vector<...>>` gives $O(1)$ average for both, so it is the build structure and the exact lookup structure. `std::map` would work too, but it pays $O(\log n)$ per operation for a sorted order I don't need at this stage.

## Prefix search: sorted vector and `lower_bound`

A hash table scatters keys, so "cach" would have to check all $n$ words. In sorted order every word with the same prefix sits side by side, so one binary search lands at the start of the block and I walk forward until the prefix stops matching. That costs $O(\log n + k)$ for $k$ matches. The path for a prefix query is:

1. Binary search the sorted vector of terms with `std::lower_bound` for the first term that is not less than the prefix.
2. Walk forward while `starts_with(prefix)` holds.
3. For each term found, look up its posting list in the `unordered_map`. This is the fast exact lookup again.

So the two structures split the work: the sorted vector answers "which words", the `unordered_map` answers "which pages". An exact query skips the vector and goes straight to the map.

The vector is built once after indexing: copy the keys out of the `unordered_map`, sort once. I chose it over `std::map` because it is more compact in memory (a `map` allocates one node per key) and friendlier to the cache. The catch is that inserting into a sorted vector is $O(n)$ because everything after the spot shifts. So this only works while the vocabulary stays static.

## Typo tolerance: trie walk with edit distance rows

Sorted order does not help with typos, since "excution" and "execution" differ in the middle. Typo tolerance uses edit distance (Levenshtein: insertions, deletions and substitutions), so "excution" to "execution" is $1$ (insert one `e`).

The edit distance table has the query's letters as columns and the stored word's letters as rows. A cell is the smallest of its left neighbor (insert), up neighbor (delete) and diagonal neighbor (substitute, or free if the letters match), plus the cost of that move. Since a row only needs the row above it, a trie walk keeps one row per level: stepping to a child computes the new row from the parent's row and the new letter. Siblings all start from the same parent row, so shared prefixes are never recomputed.

The limit $k$ is the largest distance I accept as a match. A word matches if its final cell is at most $k$. A row's smallest value can only stay the same or grow as the walk goes deeper, so once the whole row is above $k$ I skip that branch and everything below it. A bigger $k$ forgives more typos but returns more false matches and costs more time.

The trie holds only the terms. Posting lists stay in the `unordered_map`, so the trie only has to find which words are close enough.

## Exact before fuzzy: result ordering

The brief says exact matches always outrank fuzzy ones. Distance $0$ is an exact match, so ordering by distance puts it first on its own. Many results share a distance, so BM25 score breaks the tie. The comparator checks distance first and only then score:

```cpp
if (a.distance != b.distance) return a.distance < b.distance;
return a.score > b.score;
```

A fuzzy page with a very high BM25 score therefore never beats an exact page. That is deliberate, since otherwise the rule in the brief would be a suggestion.

## Top k with a bounded heap

Sorting all results costs $O(n \log n)$ when I only show the best few. Instead I keep a `std::priority_queue` of size $k$: push every result, and when the size passes $k$, pop. `priority_queue` is a max-heap by default, so with a comparator that treats "better" as "smaller", the root is the worst result kept, and that is the one that gets evicted. The cost is $O(n \log k)$ and memory stays at $k$.

## Posting list shape and deduping

For the exercise the posting list is a `vector<int>` of page numbers, built with `index[word].push_back(page)`. Pages are visited in order, so a repeat on the same page can only be the last element already stored. Deduping is then one check: `if (v.empty() || v.back() != page) v.push_back(page)`. The `empty()` guard matters because `back()` on an empty vector is undefined behavior, not a null. The `||` short circuits, so `back()` never runs on an empty vector.

The exercise also confirmed the module boundary I want: `text` works on strings already in memory and never touches files, and `extract` is what hands it one string per page.

## Safe lookup vs inserting lookup

`index[key]` on a missing key silently inserts a default entry. For a query, that means every typo would grow the vocabulary and look like a hit. The rule is to use `find()` (compared against `end()`) or `contains()` (C++20) for queries, and `[]` only where inserting is the point, such as building posting lists, where the empty default vector is exactly what I want.

## Reading without copying

Posting lists can be big, so reading one into a plain `auto` copies the whole vector, which is $O(n)$. The rule is `const auto&` when reading, so there is no copy and no accidental edit that could corrupt results, and `auto&` only when editing in place.

## Inserting: `[]`, `insert`, `emplace`, `try_emplace`

`index[key] = value` always overwrites. `insert` takes an already built pair and only adds if the key is new. `emplace` builds the pair in place from its arguments, but may build it even when the key exists, then throws it away. `try_emplace(key, args...)` builds nothing if the key exists, so it is the right choice when the value is big and I must not overwrite. While building posting lists, `index[word].push_back(...)` is simplest.

## Pre-sizing and rehash

By default `max_load_factor` is $1.0$ (entries per bucket). When the table gets past it, the bucket count grows and every entry is moved to a new bucket. `std::hash` stays the same, only the final $\text{hash} \bmod \text{bucket\_count}$ changes. A rehash invalidates iterators but not pointers to elements, and it is $O(n)$ inside an insert, so it shows up as a pause. `reserve(n)` lets me choose when it happens, so I will call it when I can estimate the vocabulary size. This links to the earlier idea of rehashing while idle: the standard container rehashes on its own, so idle-time rehash stays a v3 idea.

## Iteration order

The order of an `unordered_map` is unspecified, so nothing may depend on it. Anywhere order matters, such as tests and the saved index format in v2, I sort first. A deterministic on-disk format needs a defined order.

### What I'd improve next

- **Idle-time rehash.** Figure out how to rehash while the service is idle, to mirror production practice. The standard `unordered_map` rehashes on its own inside an insert, which shows up as a pause.
- **Live file watching.** A `watch` module with inotify, so only changed files get reindexed without a restart. Not built before Jan 4, and the planned answer to how I would improve the project.
- **Parallel extraction.** Extraction alone takes about 106 s over the baseline corpus and is mostly CPU bound, so running it across cores would shorten the first build. It stays a stretch item and would live in the layer above `extract`.
- **LLM topic breakdown and page explanation.** A breakdown of a selected PDF by topic with page ranges, then an explanation of a single page using the breakdown as context. Both are stretch items after v2.

## Day 4 [ 12 / 17 / 2026 ]
**Decisions:**
- BM25 scores pages, not whole PDFs.
- A PDF's score is the sum of its three strongest pages.
- Page length is stored once per page in a page table, not in every Posting.
- New terms are sorted and merged into the sorted `vector`, instead of switching to `std::map`.

## Scoring pages, not PDFs

The intent for the tool is to be able to run it as many times as needed, and some of those runs may be at the PDF level or at the page level. When it is complete, the tool will only reindex changed files (not everything) and update the index to reflect their entries, which gives the first run a large cost that is not reflected in future tool calls and document additions. To avoid having to re-index a PDF to return page-level results, I decided to index per page and use BM25 to suggest the best PDF matches and then the best page matches.

I also decided to score a PDF based on its three strongest pages instead of all of them, because a document may have the desired keyword on all of its pages and still not be what I'm looking for. Imagine a subtopic in a lecture, which a few slides focus on. The three strongest of those slides make up the PDF score, so that lecture should outrank a document that only mentions the keyword in passing on every page.

## Page lengths in a page table

Length is stored once per page, trading one cheap lookup for less space. Each page gets an ID, and the table is a `vector`, so the lookup is $O(1)$. The table holds the PDF, page number and length, and a Posting only needs the page ID and positions. Reading entries through a `const` reference avoids copies and accidental edits.

## Merging new terms into the sorted vector

Change detection means words get added after the vector is built, and inserting them one at a time costs $O(n)$ each. Instead I sort only the $m$ new terms and merge them with the existing $n$, which costs $O(n + m \log m)$.

I expect to add files in weekly or biweekly bursts, and I don't want the tool to lag behind them. Reads happen far more often than inserts, and a `vector` keeps terms next to each other in memory, so walking a prefix block is friendlier to the cache than a `std::map`. Both find the start of the block in $O(\log n)$.

## Day 10 [ 12 / 23 / 2026 ]
**Decisions:**
- No custom hyphen heuristic. `pdftotext` runs in default mode.

## Hyphenated words

PDFs split words like `execu-` / `tion` across lines. I planned a word list check to decide when to join them, but `pdftotext` already rejoins them by default (tested on 24.02), while `-layout` does not. The cost is that real compounds break too: `well-` / `known` becomes `wellknown`. I accept that over adding a dependency and more code.