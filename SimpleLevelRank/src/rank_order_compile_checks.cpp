#include "rank_order.hpp"

using namespace universal_rank;

constexpr GroupCounts exampleCounts{500, 20, 30, 40, 50, 60};

static_assert(globalRank(DifficultyGroup::Demon, 0, exampleCounts).value() == 1);
static_assert(globalRank(DifficultyGroup::Demon, 499, exampleCounts).value() == 500);
static_assert(globalRank(DifficultyGroup::Insane, 0, exampleCounts).value() == 501);
static_assert(globalRank(DifficultyGroup::Insane, 19, exampleCounts).value() == 520);
static_assert(globalRank(DifficultyGroup::Harder, 0, exampleCounts).value() == 521);
static_assert(!globalRank(DifficultyGroup::Insane, 20, exampleCounts).has_value());
