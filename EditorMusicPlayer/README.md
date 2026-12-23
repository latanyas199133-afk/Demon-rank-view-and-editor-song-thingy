# Editor Music Player

## Goal
Play the main-menu music track that was active when entering the Geometry Dash editor.

## Current implementation
- Captures the active menu music path after the main menu initializes and enters.
- Adds compact `MUSIC`, `STOP`, `VOL +`, `VOL -`, and `LOOP` controls to the editor UI.
- `MUSIC` starts playback, then toggles pause/resume.
- Volume changes in 10% increments from 0% to 100%.
- Looping can be toggled; the new setting applies when playback is restarted.
- Stops the preview when the editor UI exits.
- Uses the Geometry Dash 2.2081 FMODAudioEngine bindings.

## Not yet verified
- Android64 compilation against Geode 5.8.2.
- In-game control placement and touch behavior.
- Audio-channel isolation across every editor transition.
- Whether all menu-music configurations expose an active path through music ID 0.

Do not treat this as release-ready until the Android build and live editor behavior have been checked.
