#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/utils/web.hpp>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include "rank.hpp"

using namespace geode::prelude;

namespace {
    struct Group { char const* diff; int demon; };
    // Insane, Hard, Medium, Easy demon, then Insane, Harder, Hard, Normal, Easy
    constexpr Group kGroups[] = {{"-2",4},{"-2",3},{"-2",2},{"-2",1},{"5",0},{"4",0},{"3",0},{"2",0},{"1",0}};
    void later(int ms, void (*fn)()) {
        std::thread([ms, fn] {
            std::this_thread::sleep_for(std::chrono::milliseconds(ms));
            geode::queueInMainThread([fn] { fn(); });
        }).detach();
    }

    class Ranks {
        std::vector<Level> m_working[kGroupCount];
        Slot m_slots[kSlots];
        std::vector<int> m_order;
        std::unordered_map<int, int> m_index, m_extremes;
        std::unordered_map<int, std::pair<int, int>> m_found; // id -> group, position
        async::TaskHolder<web::WebResponse> m_scan, m_aredl;
        int m_current = 0, m_priority = -1, m_fails = 0, m_streak = 0, m_delay = 1000, m_approxFrom = -1;
        long long m_time = 0;
        bool m_complete = false;

        static std::filesystem::path file(char const* name) { return Mod::get()->getSaveDir() / name; }
        static void wait(int ms) { later(ms, +[] { get().step(); }); }

        bool groupDone(int g) const {
            for (int i = g * kLengths; i < (g + 1) * kLengths; ++i) if (!m_slots[i].done) return false;
            return true;
        }
        // Levels in a group: real count once scanned, the server's totals before that (-1: unknown)
        int groupCount(int g) const {
            if (groupDone(g)) return m_working[g].size();
            int sum = 0;
            for (int i = g * kLengths; i < (g + 1) * kLengths; ++i) {
                if (m_slots[i].total >= 0) sum += m_slots[i].total;
                else if (!m_slots[i].done) return -1;
            }
            return sum;
        }
        void completeGroup(int g) {
            sortGroup(m_working[g]);
            for (int i = 0; i < (int)m_working[g].size(); ++i) m_found.insert_or_assign(m_working[g][i].id, std::make_pair(g, i));
        }
        void checkGroup(int g) {
            if (!groupDone(g)) return;
            // A whole difficulty with no levels means something is wrong: scan it again
            if (m_working[g].empty()) for (int i = g * kLengths; i < (g + 1) * kLengths; ++i) m_slots[i] = {};
            else completeGroup(g);
        }
        void loadSnapshot() {
            std::ifstream in(file("ranks-v2.txt"));
            if (!(in >> m_time >> m_approxFrom)) return;
            for (int id; in >> id;) m_order.push_back(id);
            m_complete = !m_order.empty();
            for (int i = 0; i < (int)m_order.size(); ++i) m_index.emplace(m_order[i], i);
        }
        // One line per page: slot, its new state, then "id stars" pairs, ended by -1
        bool loadProgress() {
            std::ifstream in(file("scan-v3.txt"));
            std::string line;
            bool any = false;
            while (std::getline(in, line)) {
                std::istringstream s(line);
                int slot, id, stars;
                Slot state;
                if (!(s >> slot >> state.page >> state.total >> state.done >> state.capped)) continue;
                std::vector<Level> levels;
                bool whole = false;
                while (s >> id) {
                    if (id == -1) { whole = true; break; }
                    if (!(s >> stars)) break;
                    levels.push_back({id, stars});
                }
                if (!whole || slot < 0 || slot >= kSlots) continue;
                m_slots[slot] = state;
                auto& list = m_working[slot / kLengths];
                list.insert(list.end(), levels.begin(), levels.end());
                any = true;
            }
            return any;
        }
        void finish() {
            m_order.clear();
            m_index.clear();
            m_approxFrom = -1;
            std::unordered_set<int> seen;
            for (int g = 0; g < kGroupCount; ++g) {
                for (int i = g * kLengths; i < (g + 1) * kLengths; ++i)
                    if (m_slots[i].capped && m_approxFrom < 0) m_approxFrom = m_order.size();
                for (auto level : m_working[g]) if (seen.insert(level.id).second) {
                    m_index.emplace(level.id, (int)m_order.size());
                    m_order.push_back(level.id);
                }
                std::vector<Level>().swap(m_working[g]);
            }
            m_found.clear();
            m_complete = true;
            m_time = std::time(nullptr);
            {
                std::ofstream out(file("ranks-v2.tmp"));
                out << m_time << ' ' << m_approxFrom << '\n';
                for (int id : m_order) out << id << ' ';
                if (!out.flush()) return;
            }
            std::error_code error;
            std::filesystem::rename(file("ranks-v2.tmp"), file("ranks-v2.txt"), error);
            if (!error) std::filesystem::remove(file("scan-v3.txt"), error);
        }
        void advance(std::vector<Level> const& levels, bool last, bool capped) {
            auto& slot = m_slots[m_current];
            int g = m_current / kLengths;
            m_working[g].insert(m_working[g].end(), levels.begin(), levels.end());
            if (!last) ++slot.page;
            slot.done = last;
            slot.capped = slot.capped || capped;
            m_fails = 0;
            {
                std::ofstream out(file("scan-v3.txt"), std::ios::app);
                out << '\n' << m_current << ' ' << slot.page << ' ' << slot.total << ' ' << slot.done << ' ' << slot.capped;
                for (auto level : levels) out << ' ' << level.id << ' ' << level.stars;
                out << " -1";
            }
            checkGroup(g);
            // Speed back up after a long run without trouble
            if (++m_streak >= 50) { m_streak = 0; m_delay = std::max(1000, m_delay - 250); }
            wait(m_delay);
        }
        void fail(bool blocked) {
            static constexpr int delays[] = {10, 30, 120, 300, 600};
            int seconds = blocked ? 900 : delays[std::min(m_fails, 4)];
            ++m_fails;
            m_streak = 0;
            m_delay = blocked ? 3000 : std::min(m_delay + 500, 3000);
            log::warn("Scan request failed, trying again in {} s", seconds);
            wait(seconds * 1000);
        }
        void handle(web::WebResponse response) {
            auto& slot = m_slots[m_current];
            auto body = response.string().unwrapOr("");
            if (response.ok() && body == "-1") {
                if (slot.page > 0 && slot.total > 0 && slot.total < 9999 && slot.page * 10 >= slot.total) return advance({}, true, false);
                if (m_fails < 2) return fail(false);
                return advance({}, true, slot.page > 0);
            }
            auto page = response.ok() ? parsePage(body) : Page{};
            if (!page.ok) return fail(response.code() == 429 || body.find("1015") != std::string::npos);
            slot.total = page.total;
            bool last = page.levels.size() < 10 || (page.total < 9999 && (slot.page + 1) * 10 >= page.total);
            advance(page.levels, last, false);
        }
        void step() {
            if (!Mod::get()->getSettingValue<bool>("scan-levels")) return wait(10000);
            m_current = pickSlot(m_slots, m_priority);
            if (m_current < 0) return finish();
            auto const& group = kGroups[m_current / kLengths];
            auto body = fmt::format("secret=Wmfd2893gb7&gameVersion=22&binaryVersion=48&type=4&star=1&diff={}&len={}&page={}",
                group.diff, m_current % kLengths, m_slots[m_current].page);
            if (group.demon) body += fmt::format("&demonFilter={}", group.demon);
            auto request = web::WebRequest();
            request.userAgent("");
            request.header("Content-Type", "application/x-www-form-urlencoded");
            request.bodyString(body);
            request.timeout(std::chrono::seconds(30));
            m_scan.spawn("Rank scan", request.post("https://www.boomlings.com/database/getGJLevels21.php"),
                [this](web::WebResponse response) { handle(std::move(response)); });
        }
        void fetchExtremes() {
            m_aredl.spawn("AREDL list", web::WebRequest().get("https://api.aredl.net/v2/api/aredl/levels"),
                [this](web::WebResponse response) {
                    auto root = response.json().unwrapOr(matjson::Value());
                    std::vector<std::pair<int, int>> list;
                    if (response.ok()) for (auto const& item : root) {
                        if (item["status"].asString().unwrapOr("") == "Legacy") continue;
                        int id = item["level_id"].asInt().unwrapOr(0);
                        int position = item["position"].asInt().unwrapOr(0);
                        if (id > 0 && position > 0) list.emplace_back(position, id);
                    }
                    if (list.empty()) return later(60000, +[] { get().fetchExtremes(); });
                    std::sort(list.begin(), list.end());
                    int rank = 0;
                    for (auto const& entry : list) if (m_extremes.emplace(entry.second, rank + 1).second) ++rank;
                });
        }
        static std::string number(int value) {
            auto text = std::to_string(value);
            for (int at = (int)text.size() - 3; at > 0; at -= 3) text.insert(at, ",");
            return text;
        }
    public:
        static Ranks& get() { static Ranks instance; return instance; }

        void start() {
            loadSnapshot();
            bool resume = loadProgress();
            for (int g = 0; g < kGroupCount; ++g) checkGroup(g);
            later(3000, +[] { get().fetchExtremes(); });
            if (!m_complete || resume || std::time(nullptr) - m_time > 7 * 86400) wait(4000);
        }
        std::string textFor(int id, int group) {
            if (group >= 0) m_priority = group;
            if (m_extremes.empty()) return "RANK: LOADING AREDL";
            if (auto it = m_extremes.find(id); it != m_extremes.end()) return "RANK: #" + number(it->second);
            int before = m_extremes.size();
            if (m_complete) {
                auto it = m_index.find(id);
                if (it == m_index.end()) return "RANK: NOT LISTED";
                auto text = "RANK: #" + number(before + it->second + 1);
                if (m_approxFrom >= 0 && it->second >= m_approxFrom) text += " (APPROX)";
                return text;
            }
            auto it = m_found.find(id);
            if (it != m_found.end()) group = it->second.first;
            if (group < 0) return "RANK: NOT LISTED";
            bool approx = false;
            for (int g = 0; g < group; ++g) {
                int count = groupCount(g);
                if (count < 0) return "RANK: COUNTING LEVELS";
                before += count;
                if (!groupDone(g)) approx = true;
            }
            for (int i = 0; i < (group + 1) * kLengths; ++i) if (m_slots[i].capped) approx = true;
            if (it != m_found.end())
                return "RANK: #" + number(before + it->second.second + 1) + (approx ? " (APPROX)" : "");
            if (groupDone(group)) return "RANK: NOT LISTED";
            int total = groupCount(group);
            if (total < 0) return "RANK: COUNTING LEVELS";
            return "RANK: SCANNING " + number(m_working[group].size()) + " OF " + number(total);
        }
    };
}

class $modify(RankInfo, LevelInfoLayer) {
    void setupLevelInfo() {
        LevelInfoLayer::setupLevelInfo();
        updateRank(0.f);
        this->schedule(schedule_selector(RankInfo::updateRank), 1.f);
    }
    void updateRank(float) {
        if (!m_level) return;
        auto label = static_cast<CCLabelBMFont*>(this->getChildByID("rank"_spr));
        if (!label) {
            label = CCLabelBMFont::create("RANK", "goldFont.fnt");
            label->setID("rank"_spr);
            this->addChild(label, 100);
        }

        // Keep the rank right beside the Back button. Search recursively so
        // the button is found even when it lives inside a menu (GD 2.2), and
        // convert through world coordinates so menus/scale are handled.
        CCNode* backButton = this->getChildByIDRecursive("back-button");
        if (!backButton) {
            if (auto backMenu = this->getChildByIDRecursive("back-menu"))
                if (backMenu->getChildrenCount() > 0)
                    backButton = static_cast<CCNode*>(backMenu->getChildren()->objectAtIndex(0));
        }
        if (backButton) {
            auto parent = backButton->getParent();
            auto pos = backButton->getPosition();
            auto halfWidth = backButton->getContentSize().width * backButton->getScaleX() / 2.f;
            auto localCenter = this->convertToNodeSpace(parent->convertToWorldSpace(pos));
            auto localRight = this->convertToNodeSpace(parent->convertToWorldSpace(ccp(pos.x + halfWidth, pos.y)));
            label->setAnchorPoint({0.f, 0.5f});
            label->setPosition({localRight.x + 8.f, localCenter.y});
        } else {
            // Safe visual fallback for layouts where Geode/GD does not expose
            // the Back button under the expected ID.
            auto size = CCDirector::get()->getWinSize();
            label->setAnchorPoint({0.5f, 0.5f});
            label->setPosition({size.width / 2.f, size.height - 54.f});
        }

        auto text = static_cast<int>(m_level->m_stars) == 0
            ? std::string("RANK: UNRATED")
            : Ranks::get().textFor(static_cast<int>(m_level->m_levelID),
                groupOf(static_cast<int>(m_level->m_stars), static_cast<int>(m_level->m_demonDifficulty)));
        label->setString(text.c_str());
        label->limitLabelWidth(200.f, 0.45f, 0.1f);
    }
};

$on_mod(Loaded) { Ranks::get().start(); }
