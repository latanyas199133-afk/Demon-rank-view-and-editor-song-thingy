# Demon Rank View & Editor Song Player

A pair of independent Geometry Dash Geode mods targeting the project's confirmed environment:
- Geometry Dash 2.2081
- Geode 5.8.2
- Android 64-bit

## Mods

### 1. Editor Music Player
Play the currently selected menu song while working in the level editor.
Planned controls: play/pause, volume, and optional looping.

### 2. Universal Level Rank
Show a compact label on a level page in the form `RANK: #123`.
There is one continuous ranking across difficulty categories, not a separate rank counter per difficulty. The highest-ranked demon is #1; subsequent ranked levels continue the same sequence, including non-demons (Insane, Harder, etc.). The label must not restart at #1 when the difficulty changes.

## Ranking data requirement

A global rank is meaningful only when the mod has a defined, authoritative ordered dataset. The implementation must use a single ordered source/list that includes both demon and non-demon levels, or a clearly documented aggregation rule. Do not infer rank from difficulty alone, stars, downloads, or likes. If a level is absent from the chosen dataset, show no rank rather than inventing one.

The exact ranking provider / dataset is still to be selected and verified before implementing rank lookup.

## Project principles

- Keep the two mods independently buildable and installable.
- Verify all Geode hooks and APIs against the pinned SDK/version.
- Keep UI minimal and settings safe by default.
- Never claim a successful build or in-game test without evidence.

## Status

Initial repository setup. Implementation, SDK validation, Android build, and live in-game testing are pending.
