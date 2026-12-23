#include <Geode/Geode.hpp>

using namespace geode::prelude;

// Editor playback implementation is being added after verifying the
// 2.2081 FMOD channel and editor lifecycle APIs. Avoids guessing signatures
// or taking ownership of the game's music channel prematurely.
$on_mod(Loaded) {
    log::info("Editor Music Player loaded; playback controls are not implemented yet.");
}
