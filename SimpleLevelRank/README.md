# Universal Level Rank

## Goal
Display a minimal label on a level info page: `RANK: #<number>`.

## Global order
The rank sequence is continuous across difficulty groups in this order:
1. Demon
2. Insane
3. Harder
4. Hard
5. Normal
6. Easy

For example, if the Demon list contains 500 levels, the first Insane level is #501. Numbering never resets between groups.

## First implementation
The mod now adds a `RANK: #...` label to the level info page when that level ID exists in the configured order lists.

In Geode's mod settings, populate each difficulty's comma-separated level IDs from highest rank to lowest rank:
- Demon level order
- Insane level order
- Harder level order
- Hard level order
- Normal level order
- Easy level order

Example only: if the Demon field contains 500 IDs, the first ID in the Insane field receives rank #501. IDs are level IDs, not rank numbers. Do not add the same level ID to multiple groups.

## Important data limitation
The mod does not invent a global ranking dataset. The ordered level IDs must come from the ranking list/rule selected for the project. Empty lists produce no label for levels not present. The within-difficulty ordering rule/source is still awaiting the owner's decision, so the settings are a data-entry mechanism rather than a claim that a complete ranking is bundled.

## Verification
The rank arithmetic has compile-time checks, and the Android64 project has compiled. The new level-page hook and settings-driven rank lookup still need a fresh Android build and in-game testing on Geometry Dash 2.2081 / Geode 5.8.2.
