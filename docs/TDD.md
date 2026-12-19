# TDD: local course search engine

Status: DRAFT, started Thu Dec 17, 2026. Only the CLI section is filled in.

## CLI

### v1: interactive session

v1 rebuilds the index at every launch, so the tool stays open for many queries.

Start: `filesearch --dir=/mnt/usb`, then type at the `>` prompt.

| Input | Does |
|---|---|
| plain text | searches (inside a PDF, only that PDF) |
| number | picks a listed result: PDF, then page (opens it) |
| `"101"` | searches for the number instead of picking |
| `:b` | goes back |
| `:h` | shows help |
| `:q` | quits |

### After v2: add one-shot mode

`filesearch [flags] ["query"]`, for example `filesearch --dir=/mnt/usb "tlb miss"`.

- With a query: print one answer and exit. Without: start the session.
- The query is search words, not a regex. Borrow only the `grep` style flags that make sense, such as `-n 5` for the result count.
- Practical only once the saved index loads fast (target under 5 s).
- `cli` stays thin, so both modes call the same search code.

## Tokenizer (`text`)

Contract: a string goes in, an ordered list of terms comes out. Order is position. Documents and queries use the same rules.

| Rule | Input | Terms |
|---|---|---|
| Lowercase everything | `CPU` | `cpu` |
| Split on hyphens | `CSE-101` | `cse`, `101` |
| Keep `+` stuck to the end of a word | `C++`, `B+ trees`, `a+b` | `c++`; `b+`, `trees`; `a+`, `b` |
| Keep `.` only between digits | `3.14`, `Chapter 3.` | `3.14`; `chapter`, `3` |
| A period that starts a number gets a `0` | `.5` | `0.5` |
| Underscores join | `page_table` | `page_table` |
| Strip `'s` (curly apostrophe too) | `Dijkstra's` | `dijkstra` |
| Keep stop words | `of the` | `of`, `the` |

Not doing: joining words hyphenated across a line break (unlikely in this corpus).

Open: `O(n)`, ligatures, accents, Greek letters and math symbols. A sample of `pdftotext` output shows math italic letters (`𝑉𝑎𝑙𝑢𝑒`), which would not match `value`. Proposed fix: NFKC normalization before the other rules.

## Other module contracts

| Module | In | Out |
|---|---|---|
| `extract` | PDF path | list of page texts, in page order (split on form feed). A broken PDF reports an error and the run continues |
| `index` | a term | its Postings (page ID, positions). Owns the page table. Unknown term: empty list |
| `rank` | the Postings for each query term, reads query term using `const` to prevent modification | pages sorted by BM25 score, and PDFs scored by the sum of their three best pages |

## Still to write

- Test and benchmark plan
- PDF viewer that opens at a given page
