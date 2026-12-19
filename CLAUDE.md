## Status
M1 (docs and design) is done. Code starts with the `text` module. Source of truth: `docs/tdd.md` (module contracts), `docs/devlog.md` (decisions and why), and `project-plan/brief.md` (goals, scope, targets; local until the project is published).

# Milestone 1: Docs and design

Mon Dec 14 to Thu Dec 17, 2026 | 12h planned | Last updated: Wed Dec 16

## Exit gate

- [ ] `docs/brief.md`: draft 1 written by Claude at his request on Dec 15 (exception to the "docs are his to write" rule). Saved in the Project as `docs/brief.md`. Needs his read and edits. Then copy into the repo. (in progress)
- [ ] `docs/tdd.md` draft done
- [ ] `docs/devlog.md` template exists
- [ ] Repo created and pushed, `project-plan/` in `.gitignore`

## Already in hand

- [x] Project chosen, and why
- [x] Architecture and module rules (agreed in principle)
- [x] Version order v1, v2, v3 and the Jan 4 scope
- [x] First non-goals: no embeddings, GUI, custom PDF parser, image understanding
- [x] `CLAUDE.md` (in the claude.ai Project; still needs copying into the repo)
- [x] Corpus layout and environment
- [x] Improvement story (images and annotations)

## Open questions (answers get filled in here)

### Q1. Besides you, who would use this?

Answer: Other students reviewing for big exams like finals, who need a large corpus of text and images easy to access. Possible office use (searching a large document corpus) is a pitch only, not a v1 user.

### Q2. What one search would you run most often?

Answer: Topic keyword searches. Typical flow: ask what the main topics of a course are, then search keywords for one topic to review.

### Q3. Is a search result a whole PDF or a page? (new; changes index and rank)

Answer (Dec 14): PDF first, then pages within it.

- Flow: search "execution time, cache" -> ranked PDFs -> select one -> search inside it, narrowed to a page or page range.
- Also wanted: a topic-by-topic breakdown of the selected PDF.
- Decided (Dec 14): the breakdown is a QOL feature, NOT in v1/v2. One of the first v3 items, if time allows. Produced by an LLM (option C). Shows page ranges per topic, so he can accept the PDF or go back.
- v3 stretch idea: explain a selected page, using the breakdown as context.
- Open for v3: live or cached; local model or API; how to keep output consistent and useful.
- Implication: `extract` and `index` must keep page boundaries.

### Q4. Tokenizer: split "Fall 2026: CSE-101, B-trees (and B+ trees)!" Why?

Answer (partial, Dec 13):

- Hyphen joins: "CSE-101" is one term; "CSE 101" is two terms, "CSE" and "101".
- Case: leaning toward preserving source casing ("cse 101" gives "cse" and "101"). Not sure about it.

Catches still open:

- A query "CSE 101" will not match a document that wrote "CSE-101", and the reverse. Index both forms, or accept the mismatch?
- With preserved case, "trees" will not match "Trees". Fold to lowercase for matching and keep the original for display?

Decisions still to make.

Affects results, decide now:

1. Case: fold or preserve
2. Hyphens: one term, split, or both
3. Punctuation: which characters separate terms (colons, periods, slashes, apostrophes, underscores)
4. Numbers: keep as terms; decimals like 3.14
5. Symbols in coursework: "B+", "C++", "O(n)"
6. PDF oddities: ligatures like "fi", accents, Greek letters, math symbols

Shapes the design, decide before the TDD:

7. Stop words: drop or keep
8. Stemming ("tree" vs "trees"): exact match only in v1?
9. Positions: record where each term sits, so phrases like "single cycle" can work later?
10. Interface: input type; terms only, or terms with offsets (page level results may need them)

Rule, no decision needed: documents and queries go through the same tokenizer.

Test cases to answer (terms produced, and which query finds which): `CSE-101`, `cse 101`, `B+ trees`, `C++`, `3.14`

### Q5. v1 reindexes at every launch. Does the CLI stay open for many queries, or answer one and exit? (new; one-shot would reindex on every search)

Answer (Dec 14): stays open for many queries. Index once per run, since v1 rebuilds it every launch and he expects several searches per run. Later (after v2): one-off queries become practical.

### Q6. Targets: query p95, indexing speed, startup time?

Needs first: number of PDFs, total MB and pages on the USB.

Answer (Dec 15, confirmed), measured on the Dec 15 baseline corpus:

| Measure | Target |
|---|---|
| Query p95 | under 250 ms (changed from 100 ms on Dec 15 to leave room for fuzzy matching; hard limit 1 s) |
| First full build, serial | under 150 s |
| First full build, parallel (B) | under 40 s |
| Restart from saved index (v2) | under 5 s |
| Index size | under 40% of corpus text (placeholder, raised from 20% on Dec 15 because positions are stored; to be measured) |

### Q7. Final non-goals list?

Answer (in progress, Dec 15):

- Non-goal: multiple users (he said to set it aside).
- In scope (his call): fuzzy matching, ALL THREE kinds (prefix, stemming, typo tolerance). He accepts a longer schedule. Rough tripled hours: prefix 3 to 4, stemming 4 to 5, typo tolerance 8 to 10, so about 15 to 19 h. New deadline NOT set yet (about 4 to 5 more days at 3.8 h). Exact matches must outrank fuzzy ones.
- Sorted (Dec 15): STRETCH, in this priority order: 1 live file watching, 2 LLM topic breakdown, 3 page explanation. Parallel extraction (B) is also a stretch (see decisions).
- NON-GOAL: cross-platform support.
- Change detection (A): in scope.
- Phrase search: he thinks it is in scope. Proposed: in scope, which means the index stores word positions (affects index size target and the v2 on-disk format). CONFIRMED Dec 15: phrase search in scope, positions stored from v1. Index size target placeholder: 40% of corpus text (replaces 20%), to be measured.
- Sorted: file types besides PDF are a NON-GOAL.
- Q7 essentially done. Remaining: write the final list into `brief.md`.
- PM flag: fuzzy matching is new scope with no hours budgeted, and it touches the tokenizer (Q4 #8), ranking and the 100 ms target.

### Q8. The one interview sentence?

TABLED (Dec 14) until the end of Milestone 1.

Answer (draft 1, Dec 14, needs revision): "I built a document-searching engine that lets users scan over large text corpuses and find what they need with ease, and the most interesting part (thus far) was thinking about the tool's architecture in every development stage."

To fix: say how it works, size it with a number, name one concrete engineering problem.

### Q9. DSA practice language: Java or C++?

Answer (Dec 15): C++. Learn `unordered_map`, or whichever map suits the vocabulary better (TDD decision: `unordered_map` to build, a sorted structure for prefix and typo search).

## Decisions (Dec 14)

- One upfront index with page numbers recorded. No second per-PDF pass.
- Changed-file detection stays in v3. If a full reindex is too slow, it moves to v2 as mandatory. Threshold (proposed, not confirmed): 30 s.
- Without it, v2 needs a manual "reindex" command, and must report a result whose file is missing instead of failing.
- Measure extraction time on the USB (feeds Q6).

## Goals (Dec 15, his draft; checks not yet confirmed)

Personal:

- Improve C++ knowledge
- A relevant project on the resume
- Built so it can be extended into a homelab service
- Practice thinking about software architecture more concisely

Project:

- A query on his USB returns in under 1 s (loose upper bound for now)
- Works consistently on his laptop, and can be set up on another person's laptop (Docker?)
- Fast and accurate scanning and hash table building. Inaccurate = bust.

Decided (Dec 15): by Jan 4 he only needs to SHOW it would work on another laptop: clear build steps, tested on a clean Fedora setup. No cross-platform work.

Proposed checks:

- C++: explain and use RAII, smart pointers, containers unaided
- Resume: v2 pushed, README, measured numbers
- Homelab: search core works without the command loop
- Architecture: explain modules and why in 2 min
- Speed: query under 1 s
- Accuracy: every extracted word findable on the right page; 10 real searches, answer in top 3, N of 10

NOTE (Dec 15, 2:30pm): new files will keep landing on the USB. Good as test cases, but the corpus is a moving target. Record the date of the Q6 measurements and treat them as a baseline.

## Corpus baseline (Tue Dec 15, USB at /mnt/usb, will grow)

- 704 PDFs, 1.2 GB, 11,533 pages
- `pdftotext` over everything, one at a time: 106.5 s real (81 s user, 13 s system, 88% CPU). About 9 ms per page, 0.15 s per PDF.
- Mostly CPU bound, so extraction can run in parallel.
- Cache state of that run unknown (first run, so likely cold).
- Some PDFs print warnings or errors (bad numbers, "Can't get Fields array"). `extract` must tolerate them and keep going.
- 106 s breaks the proposed 30 s threshold. By the Dec 14 decision, change detection moves to v2 as mandatory, unless extraction is parallelised enough.
- DECISION (Dec 15): do BOTH. B (parallel extraction) first, in v1. A (changed-file detection) second, in v2.
- Design rule: `extract` stays a single-file "path in, text out" call. Parallelism lives in the layer above it, so `extract` stays testable.
- Rough cost (tripled): B about 4 to 5 h, A about 6 h. NOT in the 76 h.
- RE-EXAMINED Dec 15 (estimates, to be measured): A wins in everyday use, B wins on the first build and the dev loop. PROPOSED: A in scope, B stretch. CONFIRMED by him Dec 15. Machine has 16 cores (`nproc`), so CPU is not the limit for B; USB read speed would be.
- Fallback rule replaced: if time runs out, A stays in scope and B is cut.
- Hours: no cut chosen. He will work harder or extend the project.
- (Old fallback "keep B, drop A" is superseded, see above.)
- Proposed checkpoints (not confirmed): A go or no-go on Wed Dec 30, when v2 starts; any slip beyond Jan 4 gets decided then, not on Jan 3.

## MVP draft (Dec 15)

His words, framed as a product ad: "Need to find something? Type away. Typing not perfect? We'll figure it out. Press Enter, find what we think you're looking for, and read it."

Maps to: query box, typo tolerance, ranked results, reading a page.

Proposed two tiers (not confirmed):

- CORE by Mon Jan 4: exact keyword search, ranked PDFs then pages, persistent index (original plan, positions stored).
- FULL by about Tue Jan 12: change detection (A), prefix, stemming, phrase, typo tolerance, re-benchmark. About 31.5 h at 4 h per day.
- Note: his ad describes the FULL version, not the Jan 4 one.

DECIDED (Dec 15): "read" means open the PDF at that page, so diagrams are visible (extraction drops them). Depends on the PDF viewer: pick one that takes a page argument, and settle it in the TDD.

SCHEDULE (Dec 15, drawn in chat, not yet confirmed): core Jan 4 (76 h), extension Jan 5 to Jan 12 (31.5 h at 4 h per day), buffer Jan 13. Total 107.5 h. Assumes 4 h per day after Jan 4. OPEN: does winter quarter cut his hours? `schedule-and-decisions.md` NOT yet updated.

## Brief review (Dec 15)

APPLIED to `docs/brief.md` on Dec 15: 1, 2, 3 (8 of 10 is a proposal), 6.

DEFERRED on purpose: 4, 5, 7, 8 (not needed to define done; 7 waits for the confirmed schedule, 8 for his own edit).

Original list:

1. Story 1 "done when" names BM25, which is a method. Use: 10 real searches, the expected PDF in the top 3.
2. Story 5 (open the PDF at a page) has no acceptance criterion.
3. Ranking target is blank. Proposal: 8 of 10 in the top 3.
4. Tag each story as core (by Jan 4) or extension (by Jan 12).
5. Add a cut order for the extension if Jan 12 slips. Proposal: typo tolerance goes first, since it is the costliest.
6. Define how query p95 is measured (fixed query list, warm index).
7. The portability check (clean Fedora container) has no hours.
8. Remove the "written by Claude" status line once he has edited it.

## End of day 1 chat (Dec 15)

Left in M1: apply the review fixes (his edit), Q4 tokenizer rules, Q8 interview sentence, TDD draft, devlog template, repo.

Still open: confirm the redrawn schedule and whether winter quarter cuts his hours.

Wed Dec 16: learning map. He is learning `std::map` in a separate chat.

## TBD development decisions (added Wed Dec 16, from the C++ data structure lessons)

Rule: when one of these is discussed and settled, move it to `docs/devlog.md` as "I did that because ..." and mark it MOVED here. Tokenizer rules stay under Q4.

- **T1. Scored unit for BM25: a page or a whole PDF?**
  MOVED to `docs/devlog.md` (Dec 17): pages; PDF score = sum of its three strongest pages.
- **T2. How do prefix matches rank against typo matches?**
  (Exact outranking fuzzy is already decided.) Decide by: interface in the TDD draft (Thu Dec 17), final in M7.
- **T3. Stemming ("trees" finds "tree"): in scope, but where does it plug in (index time in `text`, or query time), and how does it sit with exact before fuzzy?**
  Not designed yet. Decide by: M7. Related to Q4 #8.
- **T4. Real Posting struct (doc, page, positions) and its on-disk layout.**
  Decide by: struct in the TDD (Dec 17), layout after the M5 spike.
- **T5. Typo structure: multiway trie (current lean, children in `unordered_map<char, unique_ptr<Node>>`), ternary search tree, or BK-tree.**
  Decide by: M7.
- **T6. Sorted terms vector vs `std::map`, given change detection adds words after startup (rebuild, merge, or switch to map).**
  MOVED to `docs/devlog.md` (Dec 17): sort new terms, then merge. Revisit at the Dec 30 change detection go or no-go.
- **T7. Page stats layout (page lengths, N, average length) and which module owns it.**
  Layout MOVED to `docs/devlog.md` (Dec 17): page table. Owning module still open. Decide by: TDD (Dec 17).

## Not due yet

- `pdftotext` vs MarkItDown (M3; must preserve page boundaries)
- On-disk format, unplugged USB behavior (M5)
- Idle-time rehash (v3 roadmap; just note it in the TDD)

## Daily plan

| Date | Hours | Focus |
|---|---|---|
| Mon Dec 14 | 3 | Q1, Q2, Q3; goals and users |
| Tue Dec 15 | 3 | Q6, Q7; MVP; `brief.md` done |
| Wed Dec 16 | 3 | learning map, C++ and DSA research (Q9) |
| Thu Dec 17 | 3 | TDD draft (Q4, Q5), devlog template, create repo |

## Time check (Dec 13)

Keep 12h. `CLAUDE.md`, architecture and non-goals already exist.

Trigger: if `brief.md` is not done by end of Tue Dec 15, make Wed and Thu 4h each (76h becomes 78h).

TDD note: it comes before C++ learning, so write interfaces as plain "input -> output" now and add C++ signatures at the end of M2.

## Progress log

| Date | Planned h | Actual h | Done | Carryover |
|---|---|---|---|---|
| Sun Dec 13 | 0 | 0 | planning set up | |
| Mon Dec 14 | 3 | 5+ for Dec 14 and 15 combined (split not recorded) | Day 1 chat started: reviewed M1 goals and timeline; resuming at Q3; Q3 answered (PDF then page); LLM breakdown moved to v3; Q5 answered (interactive session) | goals, Q8 |
| Tue Dec 15 | 3 | (counted in the Dec 14 row) | goals, Q5 to Q7, Q9, MVP, schedule redrawn, `brief.md` draft 1 | his review of the brief, Q4, Q8 |
| Wed Dec 16 | 3 | 3 so far (more planned: RAII and more C++) | C++ data structure lessons (`unordered_map`, `map` and `lower_bound`, edit distance and trie walk, top k heap, BM25 intuition), `devlog.md` started, TBD decisions T1 to T7 added above, master map built | his read and edits of `brief.md`, Q4, Q8, learning map doc, TDD draft, repo |
