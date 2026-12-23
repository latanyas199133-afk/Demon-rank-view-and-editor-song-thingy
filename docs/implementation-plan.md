# Implementation Plan

## Confirmed target
- Geometry Dash: 2.2081
- Geode: 5.8.2
- Platform: Android 64-bit

These targets are carried forward from the established project context and must be checked against the actual build environment before release.

## Milestones

### 0. Repository foundation
- [x] Confirm the correct repository and write permissions.
- [x] Add the project overview and requirements.
- [x] Separate the two mod specifications.
- [ ] Add buildable Geode project templates for each mod.

### 1. Editor Music Player
- [ ] Verify the 2.2081 audio APIs and editor lifecycle hooks against SDK headers.
- [ ] Build a minimal loadable Android64 mod.
- [ ] Add play/pause, volume, and looping controls.
- [ ] Verify playback cleanup on editor exit and song changes.
- [ ] Build and package a .geode artifact.

### 2. Universal Level Rank
- [ ] Choose and verify a single ordered ranking dataset spanning demons and non-demons.
- [ ] Define level identity matching and missing/unranked behavior.
- [ ] Build a minimal loadable Android64 mod.
- [ ] Add the compact `RANK: #N` label to the level page.
- [ ] Test demon-to-non-demon rank continuity and missing entries.
- [ ] Build and package a .geode artifact.

## Verification policy
A source commit is not a successful build. Report source inspection, compilation, packaging, and actual in-game/device testing separately. Do not claim Android gameplay verification unless the mod is installed and exercised in a real compatible runtime.
