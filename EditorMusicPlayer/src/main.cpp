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
    unsigned int s_savedMusicPositionMs = 0;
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
        if (s_savedMusicPositionMs > 0) {
            audio->setMusicTimeMS(s_savedMusicPositionMs, false, kEditorMusicChannel);
        }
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
            // The game cleared the dedicated channel. Recreate it at the last
            // known position instead of restarting the soundtrack at 0:00.
            audio->playMusic(s_menuMusicPath, s_loopMusic, 0.f, kEditorMusicChannel);
            if (s_savedMusicPositionMs > 0) {
                audio->setMusicTimeMS(s_savedMusicPositionMs, false, kEditorMusicChannel);
            }
        } else {
            audio->resumeMusic(kEditorMusicChannel);
            if (!s_editorMusicPaused) {
                s_savedMusicPositionMs = audio->getMusicTimeMS(kEditorMusicChannel);
            }
        }
        audio->setChannelVolume(kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume);
    }

    void refreshStatus(CCNode* root) {
        if (!root) return;
        auto menu = root->getChildByID("editor-music-player-pause-controls");
        if (!menu) return;
        if (auto old = menu->getChildByID("editor-music-player-status")) {
            old->removeFromParentAndCleanup(true);
        }
        char const* state = !s_editorMusicStarted ? "STOPPED" :
            (s_editorMusicPaused ? "PAUSED" : "PLAYING");
        auto volume = static_cast<int>(s_musicVolume * 100.f + 0.5f);
        std::string status = std::string(state) + "  |  LOOP " +
            (s_loopMusic ? "ON" : "OFF") + "  |  VOL " +
            std::to_string(volume) + "%";
        auto label = CCLabelBMFont::create(status.c_str(), "goldFont.fnt");
        if (!label) return;
        label->setScale(0.31f);
        label->setPosition({0.f, -22.f});
        label->setID("editor-music-player-status");
        menu->addChild(label);
    }

    void stopEditorMusic() {
        if (s_editorMusicStarted) {
            FMODAudioEngine::sharedEngine()->stopMusic(kEditorMusicChannel);
        }
        s_editorMusicStarted = false;
        s_editorMusicPaused = false;
        s_savedMusicPositionMs = 0;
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
            // One horizontal dock centered at the top of the pause overlay.
            menu->setPosition({winSize.width * 0.5f, winSize.height - 58.f});
            menu->setScale(std::min(1.f, std::max(0.7f, (winSize.width - 20.f) / 390.f)));

            auto makeButton = [self, menu](char const* text, float x, float y, float width, SEL_MenuHandler callback) {
                auto sprite = ButtonSprite::create(text, width, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 16.f);
                if (!sprite) return;
                auto button = CCMenuItemSpriteExtra::create(sprite, self, callback);
                if (!button) return;
                button->setPosition({x, y});
                menu->addChild(button);
            };

            makeButton("PLAY", -164.f, 0.f, 66.f, menu_selector(EditorMusicPauseLayer::onToggleEditorMusic));
            makeButton("STOP", -88.f, 0.f, 62.f, menu_selector(EditorMusicPauseLayer::onStopEditorMusic));
            makeButton("VOL -", -15.f, 0.f, 62.f, menu_selector(EditorMusicPauseLayer::onVolumeDown));
            makeButton("VOL +", 58.f, 0.f, 62.f, menu_selector(EditorMusicPauseLayer::onVolumeUp));
            // Show the active loop state directly on the control.
            auto loopSprite = ButtonSprite::create(s_loopMusic ? "LOOP: ON" : "LOOP: OFF", 82.f, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 16.f);
            if (loopSprite) {
                auto loopButton = CCMenuItemSpriteExtra::create(loopSprite, self, menu_selector(EditorMusicPauseLayer::onToggleLoop));
                if (loopButton) {
                    loopButton->setPosition({137.f, 0.f});
                    loopButton->setID("editor-music-player-loop-button");
                    menu->addChild(loopButton);
                }
            }

            auto title = CCLabelBMFont::create("EDITOR MUSIC", "goldFont.fnt");
            if (title) {
                title->setScale(0.42f);
                title->setPosition({0.f, 23.f});
                menu->addChild(title);
            }
            self->addChild(menu, 1000);
            // Move the captured menu soundtrack onto the dedicated editor channel
            // as soon as the pause overlay appears. This prevents the game's pause
            // cleanup from leaving the editor silent on the first visit.
            if (!s_editorMusicStarted && !s_menuMusicPath.empty()) {
                playMenuMusic();
            } else if (s_editorMusicStarted && FMODAudioEngine::sharedEngine()->getActiveMusic(kEditorMusicChannel).empty()) {
                // Preserve the current playback position if pause setup removed the channel.
                auto* audio = FMODAudioEngine::sharedEngine();
                audio->playMusic(s_menuMusicPath, s_loopMusic, 0.f, kEditorMusicChannel);
                if (s_savedMusicPositionMs > 0) audio->setMusicTimeMS(s_savedMusicPositionMs, false, kEditorMusicChannel);
                audio->setChannelVolume(kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume);
            }
            refreshStatus(self);
            // Restore the editor track after the pause layer has finished its own audio setup.
            keepEditorMusicPlaying();
            // The game may pause the dedicated channel after pause-layer setup.
            // Keep it alive while this overlay exists; explicit user pause still wins.
            self->schedule(schedule_selector(EditorMusicPauseLayer::maintainEditorMusic), 0.25f);
        });
    }

    void maintainEditorMusic(float) {
        keepEditorMusicPlaying();
    }

    void onToggleEditorMusic(CCObject*) {
        auto* audio = FMODAudioEngine::sharedEngine();
        if (!s_editorMusicStarted) {
            playMenuMusic();
            refreshStatus(this);
            return;
        }
        if (s_editorMusicPaused) {
            audio->resumeMusic(kEditorMusicChannel);
            s_editorMusicPaused = false;
        } else {
            audio->pauseMusic(kEditorMusicChannel);
            s_editorMusicPaused = true;
        }
        refreshStatus(this);
    }
    void onStopEditorMusic(CCObject*) { stopEditorMusic(); refreshStatus(this); }
    void onVolumeUp(CCObject*) {
        s_musicVolume = std::min(1.f, s_musicVolume + 0.1f);
        if (s_editorMusicStarted) FMODAudioEngine::sharedEngine()->setChannelVolume(kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume);
        refreshStatus(this);
    }
    void onVolumeDown(CCObject*) {
        s_musicVolume = std::max(0.f, s_musicVolume - 0.1f);
        if (s_editorMusicStarted) FMODAudioEngine::sharedEngine()->setChannelVolume(kEditorMusicChannel, AudioTargetType::MusicChannel, s_musicVolume);
        refreshStatus(this);
    }
    void onToggleLoop(CCObject*) {
        // Defer rebuilding the clicked menu item until its callback has returned.
        // Removing a CCMenuItem from inside its own activation callback can leave
        // the old sprite visible or interfere with the next tap on Android.
        s_loopMusic = !s_loopMusic;
        bool restartTrack = s_editorMusicStarted;
        bool wasPaused = s_editorMusicPaused;
        if (restartTrack) {
            auto* audio = FMODAudioEngine::sharedEngine();
            if (!audio->getActiveMusic(kEditorMusicChannel).empty()) {
                s_savedMusicPositionMs = audio->getMusicTimeMS(kEditorMusicChannel);
            }
        }
        auto resumePosition = s_savedMusicPositionMs;
        auto self = Ref<EditorMusicPauseLayer>(this);
        Loader::get()->queueInMainThread([self, restartTrack, wasPaused, resumePosition] {
            if (!self) return;
            if (auto menu = self->getChildByID("editor-music-player-pause-controls")) {
                if (auto oldButton = menu->getChildByID("editor-music-player-loop-button")) {
                    oldButton->removeFromParentAndCleanup(true);
                }
                auto sprite = ButtonSprite::create(s_loopMusic ? "LOOP: ON" : "LOOP: OFF", 82.f, 0, 0.5f, true, "goldFont.fnt", "GJ_button_01.png", 16.f);
                if (sprite) {
                    auto button = CCMenuItemSpriteExtra::create(sprite, self, menu_selector(EditorMusicPauseLayer::onToggleLoop));
                    if (button) {
                        button->setPosition({137.f, 0.f});
                        button->setID("editor-music-player-loop-button");
                        menu->addChild(button);
                    }
                }
            }
            if (restartTrack) {
                stopEditorMusic();
                s_savedMusicPositionMs = resumePosition;
                playMenuMusic();
                if (wasPaused && s_editorMusicStarted) {
                    FMODAudioEngine::sharedEngine()->pauseMusic(kEditorMusicChannel);
                    s_editorMusicPaused = true;
                }
            }
            refreshStatus(self);
        });
    }
};

// Stop the preview when leaving the editor, even if the user exits without using STOP.
class $modify(EditorMusicEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;
        // Track the soundtrack position for the entire editor session, not
        // just while the pause overlay is visible. The game can clear the
        // dedicated channel as it builds the pause menu.
        this->schedule(schedule_selector(EditorMusicEditorUI::trackEditorMusicPosition), 0.2f);
        return true;
    }

    void trackEditorMusicPosition(float) {
        if (!s_editorMusicStarted || s_editorMusicPaused) return;
        auto* audio = FMODAudioEngine::sharedEngine();
        if (!audio->getActiveMusic(kEditorMusicChannel).empty()) {
            s_savedMusicPositionMs = audio->getMusicTimeMS(kEditorMusicChannel);
        }
    }

    void onExit() {
        this->unschedule(schedule_selector(EditorMusicEditorUI::trackEditorMusicPosition));
        stopEditorMusic();
        EditorUI::onExit();
    }
};

// The editor's actual Exit button is handled by EditorPauseLayer, so stop
// our dedicated channel before Geometry Dash returns to the previous scene.
class $modify(EditorMusicExitPauseLayer, EditorPauseLayer) {
    void onExitEditor(CCObject* sender) {
        stopEditorMusic();
        EditorPauseLayer::onExitEditor(sender);
    }

    void onSaveAndExit(CCObject* sender) {
        stopEditorMusic();
        EditorPauseLayer::onSaveAndExit(sender);
    }

    void onExitNoSave(CCObject* sender) {
        stopEditorMusic();
        EditorPauseLayer::onExitNoSave(sender);
    }
};
