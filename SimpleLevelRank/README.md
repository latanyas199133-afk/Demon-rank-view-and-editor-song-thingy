# Universal Level Rank

## Goal
Display a small rank label on level pages, for example `RANK: #501`.

## Required ranking behavior
- Use one global, continuous ranking across all included level difficulties.
- Put all Demon levels first. If there are 500 Demon levels, they occupy ranks #1–#500.
- Insane levels come next, beginning at #501 in that example.
- Harder levels follow all Insane levels, then Hard, Normal, and Easy (in that order).
- Never restart numbering at #1 for each difficulty.
- If a level is not present in the selected ranking data, do not fabricate a rank.

## Ordering within each difficulty (still needs a rule)
The cross-difficulty order is defined above. Before implementing lookup, choose how levels are ordered inside each difficulty group (for example, an existing list/order or a documented deterministic rule). The project must not guess ranks from stars, downloads, likes, or difficulty labels alone.

## UI
Minimal text only: `RANK: #<number>`. No extra stats panel.

## Implementation status
- Continuous rank arithmetic is implemented in `src/rank_order.hpp`.
- Compile-time checks cover the 500-Demon example, the first Insane rank (#501), and the next group offset.
- The in-game level-page label and level-ID-to-rank dataset are not implemented yet. They remain blocked until the within-difficulty ordering rule and source are defined.
