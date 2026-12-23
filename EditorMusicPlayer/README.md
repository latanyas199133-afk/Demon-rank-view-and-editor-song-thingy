# Editor Music Player

## Goal
Allow the currently selected main-menu song to be played from inside the Geometry Dash level editor.

## Planned behavior
- A compact editor control to play/pause the selected menu song.
- Volume adjustment.
- Optional looping.
- Stop/cleanup safely when leaving the editor or changing the selected song.
- Do not interrupt unrelated game audio or leave stale playback channels behind.

## Implementation status
Not implemented yet. The next step is to inspect the exact 2.2081 / Geode 5.8.2 audio and editor APIs and establish a buildable Android64 Geode template before adding hooks.
