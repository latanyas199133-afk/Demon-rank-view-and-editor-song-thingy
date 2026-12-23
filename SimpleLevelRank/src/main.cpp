#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>

#include <algorithm>
#include <array>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_set>
#include <utility>

#include "rank_order.hpp"

using namespace geode::prelude;
using namespace universal_rank;

namespace {
    using LevelIDs = std::vector<int>;

    LevelIDs parseLevelIDs(std::string const& raw) {
        LevelIDs ids;
        std::stringstream stream(raw);
        std::string token;

        while (std::getline(stream, token, ',')) {
            try {
                auto id = std::stoi(token);
                if (id > 0) ids.push_back(id);
            }
            catch (...) {
                // Ignore empty or malformed entries instead of breaking the UI.
            }
        }
        return ids;
    }

    std::array<LevelIDs, static_cast<std::size_t>(DifficultyGroup::Count)> loadOrderedGroups() {
        auto* mod = Mod::get();
        std::array<LevelIDs, static_cast<std::size_t>(DifficultyGroup::Count)> groups = {
            parseLevelIDs(mod->getSettingValue<std::string>("demon-order")),
            parseLevelIDs(mod->getSettingValue<std::string>("insane-order")),
            parseLevelIDs(mod->getSettingValue<std::string>("harder-order")),
            parseLevelIDs(mod->getSettingValue<std::string>("hard-order")),
            parseLevelIDs(mod->getSettingValue<std::string>("normal-order")),
            parseLevelIDs(mod->getSettingValue<std::string>("easy-order"))
        };

        // A level ID can only occupy one global rank. Keep its first
        // occurrence in the highest-priority difficulty group.
        std::unordered_set<int> seen;
        for (auto& ids : groups) {
            LevelIDs unique;
            for (auto id : ids) {
                if (seen.insert(id).second) unique.push_back(id);
            }
            ids = std::move(unique);
        }
        return groups;
    }

    std::string formatRank(std::size_t rank) {
        std::string digits = std::to_string(rank);
        for (int pos = static_cast<int>(digits.size()) - 3; pos > 0; pos -= 3) {
            digits.insert(static_cast<std::size_t>(pos), ",");
        }
        return digits;
    }

    std::optional<std::size_t> getRankForLevel(int levelID) {
        auto groups = loadOrderedGroups();
        GroupCounts counts{};
        for (std::size_t i = 0; i < groups.size(); ++i) {
            counts[i] = groups[i].size();
        }

        for (std::size_t group = 0; group < groups.size(); ++group) {
            auto const& ids = groups[group];
            auto found = std::find(ids.begin(), ids.end(), levelID);
            if (found != ids.end()) {
                auto position = static_cast<std::size_t>(std::distance(ids.begin(), found));
                return globalRank(static_cast<DifficultyGroup>(group), position, counts);
            }
        }
        return std::nullopt;
    }
}

class $modify(UniversalRankLevelInfo, LevelInfoLayer) {
    void setupLevelInfo() {
        LevelInfoLayer::setupLevelInfo();

        if (auto oldLabel = this->getChildByID("universal-level-rank-label")) {
            oldLabel->removeFromParentAndCleanup(true);
        }

        if (!m_level) return;
        auto levelID = static_cast<int>(m_level->m_levelID);
        auto rank = getRankForLevel(levelID);

        // Keep the feature visibly present before a ranking dataset is configured.
        // Never invent a numeric rank for an unlisted level.
        auto labelText = rank
            ? std::string("RANK: #") + formatRank(*rank)
            : std::string("RANK: NOT SET");
        auto label = CCLabelBMFont::create(labelText.c_str(), "goldFont.fnt");
        if (!label) return;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        label->setScale(0.5f);
        label->setPosition({winSize.width / 2.f, winSize.height - 48.f});
        label->setID("universal-level-rank-label");
        this->addChild(label, 1000);
    }
};

$on_mod(Loaded) {
    log::info("Universal Level Rank loaded. Add ordered level IDs in the mod settings to enable rank labels.");
}
