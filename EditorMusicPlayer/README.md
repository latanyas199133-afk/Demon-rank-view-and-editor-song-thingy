# Editor Music Player

## Goal
Play the main-menu music track that was active when entering the Geometry Dash editor.

## Current implementation
- Captures the active menu music path from `FMODAudioEngine` when the menu initializes.
- Adds compact `MUSIC` and `STOP` controls to the editor UI.
- `MUSIC` starts playback, then toggles pause/resume.
- `STOP` stops the preview.
- Stops the preview when the editor UI exits.
- Uses the Geometry Dash 2.2081 FMODAudioEngine bindings for the playback calls.

## Not yet verified
- Android64 compilation against Geode 5.8.2.
- In-game control placement and touch behavior.
- Whether channel 0 is isolated from other music uses in every editor transition.
- Volume control and a user-facing loop setting are not included in this first implementation.

Do not treat this as release-ready until the Android build and live editor behavior have been checked.
