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

    void showCreatorList(std::vector<GreenCreator> const& creators) {
        if (creators.empty()) {
            FLAlertLayer::create(
                "Green Name Levels",
                "The creator leaderboard did not return any unregistered creators. Try again later.",
                "OK"
            )->show();
            return;
        }

        std::ostringstream message;
        message << "Unregistered creators found: " << creators.size() << "\n\n";
        auto count = std::min<std::size_t>(creators.size(), 18);
        for (std::size_t i = 0; i < count; ++i) {
            message << creators[i].name << "  (ID " << creators[i].userID << ")\n";
        }
        if (creators.size() > count) {
            message << "\nShowing the first " << count << " names from the creator leaderboard.";
        }
        FLAlertLayer::create("Green Name Creators", message.str(), "OK")->show();
    }

    void loadGreenCreators() {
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
            [](web::WebResponse response) {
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
                showCreatorList(parseGreenCreators(body));
            }
        );
    }
}

class $modify(GreenNameBrowserMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        if (!menu) return true;
        menu->setID("green-name-level-browser-menu"_spr);
        menu->setPosition({ winSize.width - 67.f, winSize.height * 0.5f - 42.f });

        auto sprite = ButtonSprite::create(
            "GREEN\nCREATORS", 92, 0, 0.7f, true,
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

    void onOpenGreenCreators(CCObject*) {
        loadGreenCreators();
    }
};
