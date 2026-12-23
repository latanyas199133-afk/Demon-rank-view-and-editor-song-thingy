#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/utils/web.hpp>

#include <algorithm>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

using namespace geode::prelude;

namespace {
    struct GreenCreator {
        int userID = 0;
        std::string name;
    };

    async::TaskHolder<web::WebResponse> s_creatorTask;
    async::TaskHolder<web::WebResponse> s_levelTask;
    std::vector<GreenCreator> s_creators;
    std::size_t s_creatorPage = 0;
    CCLayerColor* s_creatorOverlay = nullptr;

    void closeCreatorOverlay() {
        if (s_creatorOverlay) {
            s_creatorOverlay->removeFromParentAndCleanup(true);
            s_creatorOverlay = nullptr;
        }
    }

    std::vector<std::string> split(std::string const& value, char delimiter) {
        std::vector<std::string> parts;
        std::stringstream stream(value);
        std::string part;
        while (std::getline(stream, part, delimiter)) parts.push_back(part);
        return parts;
    }

    bool readInt(std::string const& value, int& result) {
        try {
            std::size_t used = 0;
            auto parsed = std::stoi(value, &used);
            if (used != value.size()) return false;
            result = parsed;
            return true;
        }
        catch (...) {
            return false;
        }
    }

    std::vector<GreenCreator> parseGreenCreators(std::string const& response) {
        std::vector<GreenCreator> creators;
        for (auto const& record : split(response, '|')) {
            if (record.empty()) continue;
            auto fields = split(record, ':');
            std::unordered_map<int, std::string> values;
            for (std::size_t i = 0; i + 1 < fields.size(); i += 2) {
                int key = 0;
                if (readInt(fields[i], key)) values[key] = fields[i + 1];
            }

            int userID = 0;
            auto name = values.find(1);
            auto id = values.find(2);
            if (name == values.end() || name->second.empty() ||
                id == values.end() || !readInt(id->second, userID) || userID <= 0) {
                continue;
            }

            // Require an explicit accountID. The creator leaderboard can insert
            // a placeholder unregistered user when the caller omits UDID; a
            // missing key must never be treated as proof that a creator is green.
            int accountID = -1;
            auto account = values.find(16);
            if (account == values.end() || !readInt(account->second, accountID)) continue;
            if (accountID != 0) continue;

            creators.push_back({ userID, name->second });
        }

        std::sort(creators.begin(), creators.end(), [](auto const& a, auto const& b) {
            return a.name < b.name;
        });
        creators.erase(std::unique(creators.begin(), creators.end(), [](auto const& a, auto const& b) {
            return a.userID == b.userID;
        }), creators.end());
        return creators;
    }

    void showCreatorPage(CCNode* parent, std::size_t page) {
        closeCreatorOverlay();
        if (!parent || s_creators.empty()) return;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        s_creatorPage = page;
        s_creatorOverlay = CCLayerColor::create({0, 0, 0, 190});
        if (!s_creatorOverlay) return;
        s_creatorOverlay->setID("green-name-creator-overlay");
        parent->addChild(s_creatorOverlay, 2000);

        auto title = CCLabelBMFont::create("GREEN NAME CREATORS", "goldFont.fnt");
        if (title) {
            title->setPosition({winSize.width * 0.5f, winSize.height - 42.f});
            title->setScale(0.6f);
            s_creatorOverlay->addChild(title);
        }

        auto menu = CCMenu::create();
        if (!menu) return;
        menu->setPosition({winSize.width * 0.5f, winSize.height * 0.5f});
        s_creatorOverlay->addChild(menu);

        constexpr std::size_t pageSize = 10;
        auto begin = page * pageSize;
        auto finish = std::min(begin + pageSize, s_creators.size());
        float firstY = 112.f;
        for (std::size_t i = begin; i < finish; ++i) {
            auto label = s_creators[i].name + "  (#" + std::to_string(s_creators[i].userID) + ")";
            auto sprite = ButtonSprite::create(label.c_str(), 230, 0, 0.55f, true,
                "goldFont.fnt", "GJ_button_01.png", 16.f);
            if (!sprite) continue;
            auto item = CCMenuItemSpriteExtra::create(
                sprite, parent, menu_selector(GreenNameBrowserMenuLayer::onSelectGreenCreator)
            );
            if (!item) continue;
            item->setTag(static_cast<int>(i));
            item->setPosition({0.f, firstY - static_cast<float>(i - begin) * 32.f});
            menu->addChild(item);
        }

        auto closeSprite = ButtonSprite::create("CLOSE", 80, 0, 0.6f, true,
            "goldFont.fnt", "GJ_button_06.png", 16.f);
        if (closeSprite) {
            auto close = CCMenuItemSpriteExtra::create(
                closeSprite, parent, menu_selector(GreenNameBrowserMenuLayer::onCloseGreenCreators)
            );
            if (close) {
                close->setPosition({-winSize.width * 0.32f, -winSize.height * 0.39f});
                menu->addChild(close);
            }
        }

        if (page > 0) {
            auto prevSprite = ButtonSprite::create("PREV", 75, 0, 0.6f, true,
                "goldFont.fnt", "GJ_button_01.png", 16.f);
            if (prevSprite) {
                auto prev = CCMenuItemSpriteExtra::create(
                    prevSprite, parent, menu_selector(GreenNameBrowserMenuLayer::onPreviousCreatorPage)
                );
                if (prev) {
                    prev->setPosition({winSize.width * -0.18f, -winSize.height * 0.39f});
                    menu->addChild(prev);
                }
            }
        }
        if (finish < s_creators.size()) {
            auto nextSprite = ButtonSprite::create("NEXT", 75, 0, 0.6f, true,
                "goldFont.fnt", "GJ_button_01.png", 16.f);
            if (nextSprite) {
                auto next = CCMenuItemSpriteExtra::create(
                    nextSprite, parent, menu_selector(GreenNameBrowserMenuLayer::onNextCreatorPage)
                );
                if (next) {
                    next->setPosition({winSize.width * 0.18f, -winSize.height * 0.39f});
                    menu->addChild(next);
                }
            }
        }

        auto count = std::to_string(begin + 1) + "-" + std::to_string(finish) +
            " OF " + std::to_string(s_creators.size());
        auto pageLabel = CCLabelBMFont::create(count.c_str(), "goldFont.fnt");
        if (pageLabel) {
            pageLabel->setScale(0.38f);
            pageLabel->setPosition({0.f, -winSize.height * 0.31f});
            menu->addChild(pageLabel);
        }
    }

    void loadCreatorLevels(int userID) {
        auto request = web::WebRequest();
        request.userAgent("");
        request.header("Content-Type", "application/x-www-form-urlencoded");
        request.timeout(std::chrono::seconds(25));
        request.bodyString(
            "secret=Wmfd2893gb7&gameVersion=22&binaryVersion=48&dvs=2&type=5&str=" +
            std::to_string(userID) + "&page=0&total=0&len=-"
        );

        s_levelTask.spawn(
            "Loading levels by selected green-name creator",
            request.post("https://www.boomlings.com/database/getGJLevels21.php"),
            [userID](web::WebResponse response) {
                if (!response.ok()) {
                    FLAlertLayer::create("Green Name Levels",
                        "Geometry Dash could not load this creator's levels. Try again later.", "OK")->show();
                    return;
                }
                auto body = response.string().unwrapOr("");
                if (body.empty() || body == "-1") {
                    FLAlertLayer::create("Green Name Levels",
                        "The level search returned no usable results.", "OK")->show();
                    return;
                }

                auto sections = split(body, '#');
                if (sections.size() < 4) {
                    FLAlertLayer::create("Green Name Levels",
                        "Geometry Dash returned an unexpected level-list response.", "OK")->show();
                    return;
                }

                std::ostringstream message;
                message << "Creator ID: " << userID << "\\n\\n";
                std::size_t count = 0;
                for (auto const& record : split(sections[0], '|')) {
                    if (record.empty()) continue;
                    auto fields = split(record, ':');
                    std::unordered_map<int, std::string> values;
                    for (std::size_t i = 0; i + 1 < fields.size(); i += 2) {
                        int key = 0;
                        if (readInt(fields[i], key)) values[key] = fields[i + 1];
                    }
                    int levelID = 0;
                    auto id = values.find(1);
                    auto name = values.find(2);
                    if (id == values.end() || name == values.end() ||
                        !readInt(id->second, levelID) || levelID <= 0) continue;

                    message << name->second << "  (ID " << levelID << ")";
                    auto stars = values.find(18);
                    auto demon = values.find(17);
                    if (demon != values.end() && demon->second == "1") message << "  DEMON";
                    else if (stars != values.end() && stars->second != "0") message << "  " << stars->second << " stars";
                    message << "\\n";
                    ++count;
                }

                auto pageInfo = split(sections[3], ':');
                int total = 0;
                if (!pageInfo.empty()) readInt(pageInfo[0], total);
                message << "\\nShowing " << count << " levels on this page.";
                if (total > static_cast<int>(count)) {
                    message << "\\nTotal uploaded levels: " << total << ".";
                    message << "\\nOnly the first page is shown for now.";
                }
                if (count == 0) message << "\\nNo public levels were returned for this creator.";
                FLAlertLayer::create("Creator Levels", message.str(), "OK")->show();
            }
        );
    }

    void loadGreenCreators(CCNode* parent) {
        auto request = web::WebRequest();
        request.userAgent("");
        request.header("Content-Type", "application/x-www-form-urlencoded");
        request.timeout(std::chrono::seconds(25));
        request.bodyString(
            "secret=Wmfd2893gb7&gameVersion=22&binaryVersion=48&dvs=2&type=creators&count=100"
        );

        s_creatorTask.spawn(
            "Loading unregistered Geometry Dash creators",
            request.post("https://www.boomlings.com/database/getGJScores20.php"),
            [parent](web::WebResponse response) {
                if (!response.ok()) {
                    FLAlertLayer::create(
                        "Green Name Levels",
                        "Geometry Dash did not return the creator leaderboard. Please try again later.",
                        "OK"
                    )->show();
                    return;
                }
                auto body = response.string().unwrapOr("");
                if (body.empty() || body == "-1") {
                    FLAlertLayer::create(
                        "Green Name Levels",
                        "The creator leaderboard returned no usable data.",
                        "OK"
                    )->show();
                    return;
                }
                s_creators = parseGreenCreators(body);
                if (s_creators.empty()) {
                    FLAlertLayer::create("Green Name Levels",
                        "The creator leaderboard did not return any unregistered creators. Try again later.", "OK")->show();
                    return;
                }
             

class $modify(GreenNameBrowserMenuLayer, MenuLayer) {
public:
    bool init();
    void onOpenGreenCreators(CCObject*);
    void onSelectGreenCreator(CCObject*);
    void onCloseGreenCreators(CCObject*);
    void onPreviousCreatorPage(CCObject*);
    void onNextCreatorPage(CCObject*);
};

 bool GreenNameBrowserMenuLayer::init() {
    if (!MenuLayer::init()) return false;
    auto winSize = CCDirector::sharedDirector()->getWinSize();
    auto menu = CCMenu::create();
    if (!menu) return true;
    menu->setID("green-name-level-browser-menu"_spr);
    menu->setPosition({ winSize.width - 67.f, winSize.height * 0.5f - 42.f });

    auto sprite = ButtonSprite::create(
        "GREEN\\nCREATORS", 92, 0, 0.7f, true,
        "goldFont.fnt", "GJ_button_01.png", 16.f
    );
    if (sprite) {
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(GreenNameBrowserMenuLayer::onOpenGreenCreators)
        );
        if (button) menu->addChild(button);
    }
    this->addChild(menu, 1000);
    return true;
}

void GreenNameBrowserMenuLayer::onOpenGreenCreators(CCObject*) { loadGreenCreators(this); }
void GreenNameBrowserMenuLayer::onSelectGreenCreator(CCObject* sender) {
    auto item = typeinfo_cast<CCNode*>(sender);
    if (!item) return;
    auto index = static_cast<std::size_t>(std::max(0, item->getTag()));
    if (index < s_creators.size()) loadCreatorLevels(s_creators[index].userID);
}
void GreenNameBrowserMenuLayer::onCloseGreenCreators(CCObject*) { closeCreatorOverlay(); }
void GreenNameBrowserMenuLayer::onPreviousCreatorPage(CCObject*) {
    if (s_creatorPage > 0) showCreatorPage(this, s_creatorPage - 1);
}
void GreenNameBrowserMenuLayer::onNextCreatorPage(CCObject*) {
    if ((s_creatorPage + 1) * 10 < s_creators.size()) showCreatorPage(this, s_creatorPage + 1);
}
