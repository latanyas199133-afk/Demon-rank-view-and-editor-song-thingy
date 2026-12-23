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
    // Use a dedicated channel so pause-menu cleanup of channel 0 cannot cut off this track.
    constexpr int kEditorMusicChannel = 1;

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

// Add the controls from customSetup, but defer node creation until the
// current pause-layer setup call has completely returned. EditorPauseLayer
// does not provide its own onEnter implementation on every platform, so an
// onEnter hook is not a reliable insertion point here.
class $modify(EditorMusicPauseLayer, EditorPauseLayer) {
    void customSetup() {
        EditorPauseLayer::customSetup();

        auto self = Ref<EditorMusicPauseLayer>(this);
        Loader::get()->queueInMainThread([self] {
            if (!self || self->getChildByID("editor-music-player-pause-controls")) return;

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            auto menu = CCMenu::create();
            if (!menu) return;
            menu->setID("editor-music-player-pause-controls"_spr);
            // A dedicated bottom row keeps the player clear of the pause menu's grey action buttons.
            menu->setPosition({winSize.width * 0.5f, 44.f});

            auto makeButton = [self, menu](char const* text, float y, SEL_MenuHandler callback) {
                auto sprite = ButtonSprite::create(text, 62, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 18.f);
                if (!sprite) return;
                auto button = CCMenuItemSpriteExtra::create(sprite, self, callback);
                if (!button) return;
                button->setPosition({0.f, y});
                menu->addChild(button);
            };

            makeButton("MUSIC", 0.f, menu_selector(EditorMusicPauseLayer::onToggleEditorMusic));
            makeButton("STOP", 0.f, menu_selector(EditorMusicPauseLayer::onStopEditorMusic));
            makeButton("VOL +", 0.f, menu_selector(EditorMusicPauseLayer::onVolumeUp));
            makeButton("VOL -", 0.f, menu_selector(EditorMusicPauseLayer::onVolumeDown));
            makeButton(s_loopMusic ? "LOOP ON" : "LOOP OFF", 0.f, menu_selector(EditorMusicPauseLayer::onToggleLoop));

            // Place each control in a compact horizontal row.
            auto children = menu->getChildren();
            for (int i = 0; i < children->count(); ++i) {
                auto* node = static_cast<CCNode*>(children->objectAtIndex(i));
                if (node && node->getTag() != -999) {
                    node->setPosition({(static_cast<float>(i) - 2.f) * 66.f, 0.f});
                }
            }

            auto title = CCLabelBMFont::create("MENU MUSIC", "goldFont.fnt");
            if (title) {
                title->setScale(0.45f);
                title->setPosition({0.f, 34.f});
                menu->addChild(title);
            }
            self->addChild(menu, 1000);
        });
    }

    void onToggleEditorMusic(CCObject*) {
        auto* audio = FMODAudioEngine::sharedEngine();
        if (!s_editorMusicStarted) { playMenuMusic(); return; }
        if (s_editorMusicPaused) {
            audio->resumeMusic(kEditorMusicChannel);
            s_editorMusicPaused = false;
        } else {
            audio->pauseMusic(kEditorMusicChannel);
            s_editorMusicPaused = true;
        }
    }
    void onStopEditorMusic(CCObject*) { stopEditorMusic(); }
    void onVolumeUp(CCObject*) {
        s_musicVolume = std::min(1.f, s_musicVolume + 0.1f);
        if (s_editorMusicStarted) FMODAudioEngine::sharedEngine()->setChannelVolume(kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume);
    }
    void onVolumeDown(CCObject*) {
        s_musicVolume = std::max(0.f, s_musicVolume - 0.1f);
        if (s_editorMusicStarted) FMODAudioEngine::sharedEngine()->setChannelVolume(kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume);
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
    }
};

// Stop the preview when leaving the editor, even if the user exits without using STOP.
class $modify(EditorMusicEditorUI, EditorUI) {
    void onExit() {
        stopEditorMusic();
        EditorUI::onExit();
    }
};
