#include <Geode/Geode.hpp>
#include <algorithm>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;

namespace {
    // The main-menu music path is captured before the editor scene replaces
    // the menu. It is then played on the editor's own music channel.
    gd::string s_menuMusicPath;
    bool s_editorMusicStarted = false;
    bool s_editorMusicPaused = false;
    bool s_loopMusic = true;
    float s_musicVolume = 0.8f;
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

        auto* audio = FMODAudioEngine::sharedEngine();
        audio->playMusic(
            s_menuMusicPath,
            s_loopMusic,
            0.f,
            kEditorMusicChannel
        );
        audio->setChannelVolume(kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume);
        s_editorMusicStarted = true;
        s_editorMusicPaused = false;
    }
}

class $modify(EditorMusicMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        captureMenuMusic();
        return true;
    }

    void onEnter() {
        MenuLayer::onEnter();
        // Recheck after the menu has entered in case its music starts after init.
        captureMenuMusic();
    }

    void captureMenuMusic() {
        auto path = FMODAudioEngine::sharedEngine()->getActiveMusic(kEditorMusicChannel);
        if (!path.empty()) {
            s_menuMusicPath = path;
        }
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
        stopButton->setPosition({0.f, -28.f});
        menu->addChild(stopButton);

        auto volumeUpButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("VOL +", 58, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 20.f),
            this,
            menu_selector(EditorMusicEditorUI::onVolumeUp)
        );
        volumeUpButton->setPosition({0.f, -56.f});
        menu->addChild(volumeUpButton);

        auto volumeDownButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("VOL -", 58, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 20.f),
            this,
            menu_selector(EditorMusicEditorUI::onVolumeDown)
        );
        volumeDownButton->setPosition({0.f, -84.f});
        menu->addChild(volumeDownButton);

        auto loopButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("LOOP", 58, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 20.f),
            this,
            menu_selector(EditorMusicEditorUI::onToggleLoop)
        );
        loopButton->setPosition({0.f, -112.f});
        menu->addChild(loopButton);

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

    void onVolumeUp(CCObject*) {
        s_musicVolume = std::min(1.f, s_musicVolume + 0.1f);
        FMODAudioEngine::sharedEngine()->setChannelVolume(
            kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume
        );
    }

    void onVolumeDown(CCObject*) {
        s_musicVolume = std::max(0.f, s_musicVolume - 0.1f);
        FMODAudioEngine::sharedEngine()->setChannelVolume(
            kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume
        );
    }

    void onToggleLoop(CCObject*) {
        s_loopMusic = !s_loopMusic;

        // If a preview is active, restart it so the new loop mode takes effect.
        if (s_editorMusicStarted) {
            auto wasPaused = s_editorMusicPaused;
            auto* audio = FMODAudioEngine::sharedEngine();
            audio->stopMusic(kEditorMusicChannel);
            s_editorMusicStarted = false;
            s_editorMusicPaused = false;
            playMenuMusic();
            if (wasPaused && s_editorMusicStarted) {
                audio->pauseMusic(kEditorMusicChannel);
                s_editorMusicPaused = true;
            }
        }

        FLAlertLayer::create(
            "Editor Music Player",
            s_loopMusic ? "Looping enabled." : "Looping disabled.",
            "OK"
        )->show();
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
