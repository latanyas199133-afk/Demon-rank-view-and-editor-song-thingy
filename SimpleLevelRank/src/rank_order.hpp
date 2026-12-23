#pragma once

#include <array>
#include <cstddef>
#include <optional>

namespace universal_rank {

// Difficulty groups are ordered exactly as requested: Demon, Insane,
// Harder, Hard, Normal, Easy.
enum class DifficultyGroup : std::size_t {
    Demon = 0,
    Insane,
    Harder,
    Hard,
    Normal,
    Easy,
    Count
};

using GroupCounts = std::array<std::size_t, static_cast<std::size_t>(DifficultyGroup::Count)>;

// Returns a 1-based global rank for a zero-based position within a group.
// The caller must supply the number of levels in every preceding group and
// the level's zero-based position in its own already-sorted group.
constexpr std::optional<std::size_t> globalRank(
    DifficultyGroup group,
    std::size_t zeroBasedPosition,
    const GroupCounts& counts
) {
    const auto groupIndex = static_cast<std::size_t>(group);
    if (groupIndex >= counts.size() || zeroBasedPosition >= counts[groupIndex]) {
        return std::nullopt;
    }

    std::size_t rank = zeroBasedPosition + 1;
    for (std::size_t i = 0; i < groupIndex; ++i) {
        rank += counts[i];
    }
    return rank;
}

} // namespace universal_rank
