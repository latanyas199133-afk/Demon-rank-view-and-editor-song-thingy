#include <Geode/Geode.hpp>
#include <algorithm>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>

using namespace geode::prelude;

namespace {
    // Capture the selected menu track before entering the editor.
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
        audio->playMusic(s_menuMusicPath, s_loopMusic, 0.f, kEditorMusicChannel);
        audio->setChannelVolume(kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume);
        s_editorMusicStarted = true;
        s_editorMusicPaused = false;
    }

    void stopEditorMusic() {
        if (s_editorMusicStarted) {
            FMODAudioEngine::sharedEngine()->stopMusic(kEditorMusicChannel);
        }
        s_editorMusicStarted = false;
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
        captureMenuMusic();
    }

    void captureMenuMusic() {
        auto path = FMODAudioEngine::sharedEngine()->getActiveMusic(kEditorMusicChannel);
        if (!path.empty()) s_menuMusicPath = path;
    }
};

// The controls live in the editor's pause popup, not over the editing canvas.
class $modify(EditorMusicPauseLayer, EditorPauseLayer) {
    void customSetup() {
        EditorPauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("editor-music-player-pause-controls"_spr);
        menu->setPosition({winSize.width / 2.f + 142.f, winSize.height / 2.f - 22.f});

        auto makeButton = [this, menu](char const* text, float y, SEL_MenuHandler callback) {
            auto button = CCMenuItemSpriteExtra::create(
                ButtonSprite::create(text, 62, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 18.f),
                this,
                callback
            );
            button->setPosition({0.f, y});
            menu->addChild(button);
        };

        makeButton("MUSIC", 42.f, menu_selector(EditorMusicPauseLayer::onToggleEditorMusic));
        makeButton("STOP", 10.f, menu_selector(EditorMusicPauseLayer::onStopEditorMusic));
        makeButton("VOL +", -22.f, menu_selector(EditorMusicPauseLayer::onVolumeUp));
        makeButton("VOL -", -54.f, menu_selector(EditorMusicPauseLayer::onVolumeDown));
        makeButton(s_loopMusic ? "LOOP ON" : "LOOP OFF", -86.f, menu_selector(EditorMusicPauseLayer::onToggleLoop));

        this->addChild(menu, 1000);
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
        stopEditorMusic();
    }

    void onVolumeUp(CCObject*) {
        s_musicVolume = std::min(1.f, s_musicVolume + 0.1f);
        if (s_editorMusicStarted) {
            FMODAudioEngine::sharedEngine()->setChannelVolume(
                kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume
            );
        }
    }

    void onVolumeDown(CCObject*) {
        s_musicVolume = std::max(0.f, s_musicVolume - 0.1f);
        if (s_editorMusicStarted) {
            FMODAudioEngine::sharedEngine()->setChannelVolume(
                kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume
            );
        }
    }

    void onToggleLoop(CCObject*) {
        s_loopMusic = !s_loopMusic;
        if (s_editorMusicStarted) {
            bool wasPaused = s_editorMusicPaused;
            stopEditorMusic();
            playMenuMusic();
            if (wasPaused && s_editorMusicStarted) {
                FMODAudioEngine::sharedEngine()->pauseMusic(kEditorMusicChannel);
                s_editorMusicPaused = true;
            }
        }
        FLAlertLayer::create(
            "Editor Music Player",
            s_loopMusic ? "Looping enabled. Reopen the pause menu to refresh the button label." :
                          "Looping disabled. Reopen the pause menu to refresh the button label.",
            "OK"
        )->show();
    }
};

// Stop the preview when leaving the editor, even if the user exits without using STOP.
class $modify(EditorMusicEditorUI, EditorUI) {
    void onExit() {
        stopEditorMusic();
        EditorUI::onExit();
    }
};
