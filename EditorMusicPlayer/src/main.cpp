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

    void keepEditorMusicPlaying() {
        if (!s_editorMusicStarted || s_editorMusicPaused || s_menuMusicPath.empty()) return;

        auto* audio = FMODAudioEngine::sharedEngine();
        auto activePath = audio->getActiveMusic(kEditorMusicChannel);
        // The editor pause layer may pause or clear music while it is being created.
        // Resume the existing track when possible; only restart if the channel was cleared.
        if (activePath.empty()) {
            audio->playMusic(s_menuMusicPath, s_loopMusic, 0.f, kEditorMusicChannel);
        } else {
            audio->resumeMusic(kEditorMusicChannel);
        }
        audio->setChannelVolume(kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume);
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
        // The main-menu soundtrack is on the default music channel (0), not our editor channel.
        auto path = FMODAudioEngine::sharedEngine()->getActiveMusic(0);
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
            // Compact two-row control dock centered along the top edge of the pause overlay.
            menu->setPosition({winSize.width * 0.5f, winSize.height - 48.f});

            auto makeButton = [self, menu](char const* text, float x, float y, float width, SEL_MenuHandler callback) {
                auto sprite = ButtonSprite::create(text, width, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 16.f);
                if (!sprite) return;
                auto button = CCMenuItemSpriteExtra::create(sprite, self, callback);
                if (!button) return;
                button->setPosition({x, y});
                menu->addChild(button);
            };

            // Playback controls on the first row; sound and looping controls on the second.
            makeButton("PLAY / PAUSE", -54.f, 2.f, 104.f, menu_selector(EditorMusicPauseLayer::onToggleEditorMusic));
            makeButton("STOP", 54.f, 2.f, 68.f, menu_selector(EditorMusicPauseLayer::onStopEditorMusic));
            makeButton("VOL -", -76.f, -27.f, 68.f, menu_selector(EditorMusicPauseLayer::onVolumeDown));
            makeButton("VOL +", 0.f, -27.f, 68.f, menu_selector(EditorMusicPauseLayer::onVolumeUp));
            makeButton("LOOP", 76.f, -27.f, 68.f, menu_selector(EditorMusicPauseLayer::onToggleLoop));

            auto title = CCLabelBMFont::create("EDITOR MUSIC", "goldFont.fnt");
            if (title) {
                title->setScale(0.45f);
                title->setPosition({0.f, 27.f});
                menu->addChild(title);
            }
            self->addChild(menu, 1000);
            // Restore the editor track after the pause layer has finished its own audio setup.
            keepEditorMusicPlaying();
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
