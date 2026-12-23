#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;

namespace {
    // The main-menu music path is captured before the editor scene replaces
    // the menu. It is then played on the editor's own music channel.
    gd::string s_menuMusicPath;
    bool s_editorMusicStarted = false;
    bool s_editorMusicPaused = false;
    constexpr int kEditorMusicChannel = 0;

    void playMenuMusic() {
        if (s_menuMusicPath.empty()) {
            FLAlertLayer::create(
                "Editor Music Player",
                "I couldn't find an active main-menu music track. Return to the main menu, let its music start, and reopen the editor.",
                "OK"
            )->show();
            return;
        }

        FMODAudioEngine::sharedEngine()->playMusic(
            s_menuMusicPath,
            true,
            0.f,
            kEditorMusicChannel
        );
        s_editorMusicStarted = true;
        s_editorMusicPaused = false;
    }
}

class $modify(EditorMusicMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        // Capture the currently active main-menu track for use in the editor.
        auto* audio = FMODAudioEngine::sharedEngine();
        auto path = audio->getActiveMusic(kEditorMusicChannel);
        if (!path.empty()) {
            s_menuMusicPath = path;
        }
        return true;
    }
};

class $modify(EditorMusicEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({winSize.width - 54.f, winSize.height - 34.f});
        menu->setID("editor-music-controls"_spr);

        auto playButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("MUSIC", 58, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 20.f),
            this,
            menu_selector(EditorMusicEditorUI::onToggleEditorMusic)
        );
        playButton->setPosition({0.f, 0.f});
        menu->addChild(playButton);

        auto stopButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("STOP", 58, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 20.f),
            this,
            menu_selector(EditorMusicEditorUI::onStopEditorMusic)
        );
        stopButton->setPosition({0.f, -30.f});
        menu->addChild(stopButton);

        this->addChild(menu, 1000);
        return true;
    }

    void onToggleEditorMusic(CCObject*) {
        auto* audio = FMODAudioEngine::sharedEngine();
        if (!s_editorMusicStarted) {
            playMenuMusic();
            return;
        }

        if (s_editorMusicPaused) {
            audio->resumeMusic(kEditorMusicChannel);
            s_editorMusicPaused = false;
        }
        else {
            audio->pauseMusic(kEditorMusicChannel);
            s_editorMusicPaused = true;
        }
    }

    void onStopEditorMusic(CCObject*) {
        FMODAudioEngine::sharedEngine()->stopMusic(kEditorMusicChannel);
        s_editorMusicStarted = false;
        s_editorMusicPaused = false;
    }

    void onExit() {
        if (s_editorMusicStarted) {
            FMODAudioEngine::sharedEngine()->stopMusic(kEditorMusicChannel);
            s_editorMusicStarted = false;
            s_editorMusicPaused = false;
        }
        EditorUI::onExit();
    }
};
