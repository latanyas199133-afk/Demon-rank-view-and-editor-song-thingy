# Demon Rank View & Editor Song Player

Two independent Geometry Dash Geode mods targeting Geometry Dash 2.2081, Geode 5.8.2, Android 64-bit.

## Editor Music Player
Adds editor controls for the main-menu music track captured when entering the editor:
- Play / pause
- Stop
- Volume up / down
- Loop toggle

The first Android64 build has succeeded. It still needs live in-game testing for audio-channel behavior and button placement.

## Universal Level Rank
Adds a small `RANK: #<number>` label to a level's info page when that level ID is present in the configured order lists.

Global difficulty order:
1. Demon
2. Insane
3. Harder
4. Hard
5. Normal
6. Easy

Example: if 500 Demon level IDs are listed, the first Insane ID receives rank #501.

The mod settings currently accept comma-separated level IDs for each difficulty, ordered from highest rank to lowest. A complete ranking list is not bundled because the source/order within each difficulty still needs to be selected; missing IDs are not assigned invented ranks.

## Build and test status
- Initial Android64 builds for both mods succeeded.
- A second build is running for the settings-driven rank label implementation.
- No in-game test has been completed yet.
