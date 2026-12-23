#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/utils/web.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <ctime>
#include <fstream>
#include <filesystem>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

#include "rank_order.hpp"

using namespace geode::prelude;
using namespace universal_rank;

namespace {
    using LevelIDs = std::vector<int>;
    constexpr std::array<char const*, 6> kGroupNames = {
        "demon", "insane", "harder", "hard", "normal", "easy"
    };
    constexpr std::array<char const*, 6> kGroupDiffs = {
        "-2", "5", "4", "3", "2", "1"
    };
    constexpr char const* kEndpoint =
        "https://www.boomlings.com/database/getGJLevels21.php";

    std::string joinIDs(LevelIDs const& ids) {
        std::ostringstream out;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            if (i) out << ',';
            out << ids[i];
        }
        return out.str();
    }

    LevelIDs parseIDs(std::string const& raw) {
        LevelIDs ids;
        std::stringstream stream(raw);
        std::string token;
        while (std::getline(stream, token, ',')) {
            try {
                int id = std::stoi(token);
                if (id > 0) ids.push_back(id);
            }
            catch (...) {}
        }
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
        return ids;
    }

    std::vector<std::string> split(std::string const& value, char delimiter) {
        std::vector<std::string> parts;
        std::stringstream stream(value);
        std::string part;
        while (std::getline(stream, part, delimiter)) parts.push_back(part);
        return parts;
    }

    bool parseInt(std::string const& value, int& out) {
        try {
            std::size_t used = 0;
            int parsed = std::stoi(value, &used);
            if (used != value.size()) return false;
            out = parsed;
            return true;
        }
        catch (...) {
            return false;
        }
    }

    std::vector<int> extractLevelIDs(std::string const& levelSection) {
        std::vector<int> ids;
        for (auto const& level : split(levelSection, '|')) {
            if (level.empty()) continue;
            auto firstColon = level.find(':');
            if (firstColon == std::string::npos || level.substr(0, firstColon) != "1") {
                throw std::runtime_error("Level object is missing its ID field");
            }
            auto secondColon = level.find(':', firstColon + 1);
            if (secondColon == std::string::npos) {
                throw std::runtime_error("Level object has an incomplete ID field");
            }
            int id = 0;
            if (!parseInt(level.substr(firstColon + 1, secondColon - firstColon - 1), id) || id <= 0) {
                throw std::runtime_error("Invalid level ID in server response");
            }
            ids.push_back(id);
        }
        return ids;
    }

    class RankDatabase {
    public:
        static RankDatabase& get() {
            static RankDatabase instance;
            return instance;
        }

        void initialize() {
            if (m_initialized) return;
            m_initialized = true;
            loadSnapshot();
            bool hasProgress = loadProgress();

            auto now = std::chrono::system_clock::now();
            bool stale = !m_ready ||
                now - m_snapshotTime > std::chrono::hours(24 * 7);

            if (!hasProgress) {
                if (stale) {
                    m_group = 0;
                    m_page = 0;
                    m_total = 0;
                    m_working = {};
                }
                else {
                    m_group = kGroupNames.size();
                }
            }
            else if (stale && m_group >= kGroupNames.size()) {
                m_group = 0;
                m_page = 0;
                m_total = 0;
                m_working = {};
            }
            if (m_group < kGroupNames.size()) {
                m_fetching = true;
                requestNext();
            }
        }

        std::optional<std::size_t> rankFor(int levelID) const {
            // Keep using the last complete snapshot while a refresh runs.
            // On a first install, completed difficulty groups become usable
            // immediately instead of waiting for all six groups to finish.
            auto const& source = m_ready ? m_groups : m_working;
            auto completedGroups = m_ready ? source.size() : m_group;

            GroupCounts counts{};
            for (std::size_t i = 0; i < completedGroups; ++i) {
                counts[i] = source[i].size();
            }

            for (std::size_t group = 0; group < completedGroups; ++group) {
                auto const& ids = source[group];
                auto found = std::lower_bound(ids.begin(), ids.end(), levelID);
                if (found != ids.end() && *found == levelID) {
                    auto position = static_cast<std::size_t>(
                        std::distance(ids.begin(), found)
                    );
                    return globalRank(
                        static_cast<DifficultyGroup>(group), position, counts
                    );
                }
            }
            return std::nullopt;
        }

        bool isReady() const { return m_ready; }
        bool isFetching() const { return m_fetching; }

    private:
        std::array<LevelIDs, 6> m_groups;
        std::array<LevelIDs, 6> m_working;
        async::TaskHolder<web::WebResponse> m_task;
        std::size_t m_group = 0;
        std::size_t m_page = 0;
        std::size_t m_total = 0;
        int m_retryCount = 0;
        bool m_initialized = false;
        bool m_ready = false;
        bool m_fetching = false;
        std::chrono::system_clock::time_point m_snapshotTime{};

        std::filesystem::path snapshotPath() const {
            return Mod::get()->getSaveDir() / "rankings-cache.txt";
        }
        std::filesystem::path progressPath() const {
            return Mod::get()->getSaveDir() / "rankings-progress.txt";
        }

        bool loadSnapshot() {
            std::ifstream in(snapshotPath());
            std::string header;
            if (!std::getline(in, header) || header != "ULRANKS1") return false;

            long long timestamp = 0;
            if (!(in >> timestamp)) return false;
            std::string line;
            std::getline(in, line);

            std::array<LevelIDs, 6> loaded;
            for (std::size_t i = 0; i < loaded.size(); ++i) {
                if (!std::getline(in, line)) return false;
                auto colon = line.find(':');
                if (colon == std::string::npos) return false;
                loaded[i] = parseIDs(line.substr(colon + 1));
            }

            m_groups = std::move(loaded);
            m_snapshotTime = std::chrono::system_clock::from_time_t(
                static_cast<std::time_t>(timestamp)
            );
            m_ready = true;
            return true;
        }

        bool loadProgress() {
            std::ifstream in(progressPath());
            std::string header;
            if (!std::getline(in, header) || header != "ULPROGRESS1") return false;

            if (!(in >> m_group >> m_page >> m_total)) return false;
            std::string line;
            std::getline(in, line);
            for (std::size_t i = 0; i < m_working.size(); ++i) {
                if (!std::getline(in, line)) return false;
                auto colon = line.find(':');
                if (colon == std::string::npos) return false;
                m_working[i] = parseIDs(line.substr(colon + 1));
            }
            if (m_group > kGroupNames.size()) {
                m_group = 0;
                m_page = 0;
                m_total = 0;
                m_working = {};
                return false;
            }
            return true;
        }

        bool writeAtomically(std::filesystem::path const& destination, std::string const& contents) {
            auto temporary = destination;
            temporary += ".tmp";
            {
                std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
                if (!out) return false;
                out.write(contents.data(), static_cast<std::streamsize>(contents.size()));
                out.flush();
                if (!out.good()) {
                    out.close();
                    std::error_code ignored;
                    std::filesystem::remove(temporary, ignored);
                    return false;
                }
            }
            std::error_code error;
            std::filesystem::rename(temporary, destination, error);
            if (error) {
                std::error_code ignored;
                std::filesystem::remove(temporary, ignored);
                log::error("Could not replace ranking cache {}: {}", destination.string(), error.message());
                return false;
            }
            return true;
        }

        void saveProgress() {
            std::ostringstream contents;
            contents << "ULPROGRESS1\n";
            contents << m_group << ' ' << m_page << ' ' << m_total << '\n';
            for (std::size_t i = 0; i < m_working.size(); ++i) {
                contents << kGroupNames[i] << ':' << joinIDs(m_working[i]) << '\n';
            }
            if (!writeAtomically(progressPath(), contents.str())) {
                log::warn("Could not safely save Universal Level Rank progress");
            }
        }

        void publishSnapshot() {
            auto now = std::chrono::system_clock::now();
            auto timestamp = std::chrono::system_clock::to_time_t(now);
            auto normalized = m_working;
            std::unordered_set<int> seen;
            std::ostringstream contents;
            contents << "ULRANKS1\n" << timestamp << '\n';
            for (std::size_t i = 0; i < normalized.size(); ++i) {
                auto& ids = normalized[i];
                std::sort(ids.begin(), ids.end());
                ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
                LevelIDs unique;
                unique.reserve(ids.size());
                for (int id : ids) {
                    if (seen.insert(id).second) unique.push_back(id);
                }
                ids = std::move(unique);
                contents << kGroupNames[i] << ':' << joinIDs(ids) << '\n';
            }

            if (!writeAtomically(snapshotPath(), contents.str())) {
                log::error("Could not safely publish Universal Level Rank cache; retaining previous snapshot");
                return;
            }

            m_working = normalized;
            m_groups = normalized;
            m_snapshotTime = now;
            m_ready = true;
            log::info(
                "Universal Level Rank data refreshed: {} rated levels",
                m_groups[0].size() + m_groups[1].size() +
                m_groups[2].size() + m_groups[3].size() +
                m_groups[4].size() + m_groups[5].size()
            );
        }

        void scheduleNext() {
            std::thread([this] {
                std::this_thread::sleep_for(std::chrono::milliseconds(1000));
                geode::queueInMainThread([this] {
                    requestNext();
                });
            }).detach();
        }

        void requestNext() {
            if (!m_fetching || m_group >= kGroupNames.size()) {
                if (m_group >= kGroupNames.size()) {
                    publishSnapshot();
                    m_fetching = false;
                    saveProgress();
                }
                return;
            }

            auto body =
                std::string("secret=Wmfd2893gb7") +
                "&gameVersion=22&binaryVersion=48&dvs=2&type=4&diff=" +
                kGroupDiffs[m_group] +
                "&star=1&page=" + std::to_string(m_page) +
                "&total=" + std::to_string(m_total) +
                "&len=-";

            auto request = web::WebRequest();
            request.userAgent("");
            request.header("Content-Type", "application/x-www-form-urlencoded");
            request.bodyString(body);
            request.timeout(std::chrono::seconds(30));

            auto future = request.post(kEndpoint);
            m_task.spawn(
                "Updating rated level ranking data",
                std::move(future),
                [this](web::WebResponse response) {
                    if (!response.ok()) {
                        retryOrStop("HTTP " + std::to_string(response.code()));
                        return;
                    }

                    auto payload = response.string().unwrapOr("");
                    log::debug(
                        "Universal Level Rank response: HTTP {}, {} bytes, preview: {}",
                        response.code(), payload.size(),
                        payload.substr(0, std::min<std::size_t>(payload.size(), 180))
                    );
                    try {
                        if (payload.empty() || payload == "-1") {
                            throw std::runtime_error("Geometry Dash server rejected the search");
                        }
                        auto parts = split(payload, '#');
                        if (parts.size() < 4) {
                            throw std::runtime_error("Unexpected level-search response format");
                        }

                        auto ids = extractLevelIDs(parts[0]);
                        auto pageInfo = split(parts[3], ':');
                        if (pageInfo.size() < 3) {
                            throw std::runtime_error("Missing page information");
                        }

                        int total = 0;
                        int offset = 0;
                        int amount = 0;
                        if (!parseInt(pageInfo[0], total) ||
                            !parseInt(pageInfo[1], offset) ||
                            !parseInt(pageInfo[2], amount) ||
                            total < 0 || offset < 0 || amount < 0) {
                            throw std::runtime_error("Invalid page information");
                        }

                        if (offset != static_cast<int>(m_page * 10)) {
                            throw std::runtime_error("Server pagination offset did not match the requested page");
                        }
                        if (m_page == 0) {
                            m_total = static_cast<std::size_t>(total);
                        }
                        else if (static_cast<std::size_t>(total) != m_total) {
                            // A changing total means new ratings shifted the recent-search pages.
                            // Restart this tier rather than publish a dataset with skipped entries.
                            m_working[m_group].clear();
                            m_page = 0;
                            m_total = 0;
                            m_retryCount = 0;
                            saveProgress();
                            scheduleNext();
                            return;
                        }

                        auto expectedOnPage = std::min<std::size_t>(
                            10, m_total > static_cast<std::size_t>(offset)
                                ? m_total - static_cast<std::size_t>(offset) : 0
                        );
                        if (ids.size() != expectedOnPage ||
                            amount != static_cast<int>(ids.size())) {
                            throw std::runtime_error(
                                "Server page count did not match its level data (reported " +
                                std::to_string(amount) + ", parsed " +
                                std::to_string(ids.size()) + ")"
                            );
                        }
                        if (!ids.empty()) {
                            auto& target = m_working[m_group];
                            target.insert(target.end(), ids.begin(), ids.end());
                        }

                        auto expectedPages = (m_total + 9) / 10;
                        if (m_page + 1 < expectedPages) {
                            ++m_page;
                        }
                        else {
                            auto& completed = m_working[m_group];
                            std::sort(completed.begin(), completed.end());
                            completed.erase(
                                std::unique(completed.begin(), completed.end()),
                                completed.end()
                            );
                            completed.shrink_to_fit();
                            ++m_group;
                            m_page = 0;
                            m_total = 0;
                        }

                        m_retryCount = 0;
                        saveProgress();
                        scheduleNext();
                    }
                    catch (std::exception const& error) {
                        retryOrStop(error.what());
                    }
                }
            );
        }

        void retryOrStop(std::string const& reason) {
            if (m_retryCount++ < 4) {
                log::warn("Universal Level Rank request failed; retrying: {}", reason);
                scheduleNext();
                return;
            }
            m_fetching = false;
            saveProgress();
            log::warn(
                "Universal Level Rank data update paused at group {} page {}: {}",
                m_group, m_page, reason
            );
        }
    };

    std::string formatRank(std::size_t rank) {
        std::string digits = std::to_string(rank);
        for (int pos = static_cast<int>(digits.size()) - 3; pos > 0; pos -= 3) {
            digits.insert(static_cast<std::size_t>(pos), ",");
        }
        return digits;
    }
}

class $modify(UniversalRankLevelInfo, LevelInfoLayer) {
    void setupLevelInfo() {
        LevelInfoLayer::setupLevelInfo();
        refreshRankLabel(0.f);
        // The ranking download may finish while this level-info screen is open.
        // Recompute the label periodically instead of leaving stale UPDATING text.
        this->schedule(schedule_selector(UniversalRankLevelInfo::refreshRankLabel), 1.f);
    }

    void refreshRankLabel(float) {
        if (auto oldLabel = this->getChildByID("universal-level-rank-label")) {
            oldLabel->removeFromParentAndCleanup(true);
        }
        if (!m_level) return;

        auto levelID = static_cast<int>(m_level->m_levelID);
        auto& database = RankDatabase::get();
        auto rank = database.rankFor(levelID);

        std::string labelText;
        if (rank) {
            labelText = "RANK: #" + formatRank(*rank);
        }
        else if (database.isFetching()) {
            labelText = "RANK: CALCULATING";
        }
        else if (!database.isReady()) {
            labelText = "RANK: UNAVAILABLE";
        }
        else {
            labelText = "RANK: NOT FOUND";
        }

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
    log::info("Universal Level Rank loaded; checking cached rankings and starting refresh if needed.");
    RankDatabase::get().initialize();
}
