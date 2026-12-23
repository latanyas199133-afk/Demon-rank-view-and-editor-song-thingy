#include <Geode/Geode.hpp>
#include "rank_order.hpp"

using namespace geode::prelude;

// The ordering arithmetic is isolated and deterministic. Level-list
// retrieval, within-difficulty sorting, and the in-game label hook are
// intentionally not guessed; they require a verified ranking data source
// and verified 2.2081 level-page APIs.
$on_mod(Loaded) {
    log::info("Universal Level Rank loaded; ranking data integration is pending.");
}
