# Demon Rank View & Editor Song Player

Two independent Geometry Dash Geode mods targeting:
- Geometry Dash 2.2081
- Geode 5.8.2
- Android 64-bit

## Mods

### Editor Music Player
The first implementation captures the active main-menu music path and adds `MUSIC` (play/pause) and `STOP` controls to the editor. See [EditorMusicPlayer](EditorMusicPlayer/README.md).

### Universal Level Rank
Displays a minimal label in the form `RANK: #123`. Ranking is continuous across difficulty groups:
1. Demon
2. Insane
3. Harder
4. Hard
5. Normal
6. Easy

For example, with 500 Demon levels, the first Insane level is #501. Numbering never resets when the difficulty changes.

## Ranking data requirement
The arithmetic for continuous numbering is implemented and compile-time checked. The level dataset and ordering *within* each difficulty group still need a defined source/rule. The mod must not invent ranks or infer them from stars, downloads, or likes.

## Verification policy
The project is not considered finished until both Android64 builds succeed and the mods are tested in Geometry Dash. A successful compile is not the same as an in-game test.
