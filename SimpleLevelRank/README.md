# Universal Level Rank

## Goal
Display a small rank label on level pages, for example `RANK: #1,245`.

## Required ranking behavior
- One global, continuous ranking across all included level difficulties.
- The top demon is rank #1.
- After the demon entries, the rank sequence continues into non-demon levels (Insane, Harder, etc.).
- Never restart numbering at #1 for each difficulty.
- If a level is not present in the selected ranking dataset, do not fabricate a rank.

## Data-source decision (blocking)
Before implementing rank lookup, select and verify the authoritative ordered dataset and its inclusion rules. The project must not guess ranks from stars, downloads, likes, or difficulty labels. The chosen source must provide a single ordered sequence spanning demon and non-demon levels, or the project must define and document a deterministic aggregation rule.

## UI
Minimal text only: `RANK: #<number>`. No extra stats panel.
