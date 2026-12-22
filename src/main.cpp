
#include &lt;Geode/Geode.hpp&gt;
#include &lt;Geode/modify/MenuLayer.hpp&gt;
#include &lt;Geode/modify/PauseLayer.hpp&gt;
#include &lt;Geode/modify/CheckpointObject.hpp&gt;
#include &lt;Geode/modify/GJBaseGameLayer.hpp&gt;
#include &lt;Geode/modify/PlayLayer.hpp&gt;
#include &lt;Geode/ui/BasedButtonSprite.hpp&gt;
#include &lt;imgui-cocos.hpp&gt;
#include &lt;filesystem&gt;
#include "core.hpp"
#include "nbot_ui.hpp"

using namespace geode::prelude;

static nbot::State g_state;
static bool g_injecting = false;

// Open nBot and block game input while the menu is visible.
static void openNBot() {
    g_state.open = true;

    ImGuiCocos::get().setInputMode(
        ImGuiCocos::InputMode::Blocking
    );

    ImGuiCocos::get().setVisible(true);
}

// Close nBot and restore normal game input.
static void closeNBot() {
    g_state.open = false;

    ImGuiCocos::get().setVisible(false);

    ImGuiCocos::get().setInputMode(
        ImGuiCocos::InputMode::Default
    );
}

// Restart the level after Record/Play.
static void restartLevel() {
    auto play = PlayLayer::get();

    if (!play)
        return;

    if (auto scene = CCDirector::get()->getRunningScene()) {
        if (auto pause = scene->getChildByType&lt;PauseLayer&gt;(0))
            pause->onResume(nullptr);
    }

    play->resetLevelFromStart();
}

$on_mod(Loaded) {
    nbot::Engine::get().setDirectory(
        std::filesystem::path(
            Mod::get()->getSaveDir().native()
        ) / "macros"
    );

    ImGuiCocos::get().setup([] {
        // Load Poppins font.
        auto font = Mod::get()->getResourcesDir()
            / "Poppins-Medium.ttf";

        std::error_code ec;

        // Convert Geode Path to std::filesystem::path.
        if (std::filesystem::exists(
            std::filesystem::path(font.string()), ec
        )) {
            ImGui::GetIO().Fonts->AddFontFromFileTTF(
                font.string().c_str(), 48.f
            );
        }

    }).draw([] {
        nbot::Draw(g_state);

        if (g_state.restart) {
            g_state.restart = false;

            closeNBot();

            if (PlayLayer::get()) {
                queueInMainThread([] {
                    restartLevel();
                });
            }
        }

        if (!g_state.open) {
            closeNBot();
        }
    });

    closeNBot();
}

// Save player physics with practice checkpoints.
struct PlayerSnapshot {
    double yVelocity = 0;
    double xVelocity = 0;
    bool valid = false;

    void save(PlayerObject* p) {
        if (!p)
            return;

        yVelocity = p->m_yVelocity;
        xVelocity = p->m_platformerXVelocity;
        valid = true;
    }

    void load(PlayerObject* p) const {
        if (!p || !valid)
            return;

        p->m_yVelocity = yVelocity;
        p->m_platformerXVelocity = xVelocity;
    }
};

class $modify(NBotCheckpoint, CheckpointObject) {
    struct Fields {
        PlayerSnapshot one, two;
    };
};

class $modify(GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (PlayLayer::get() && !g_injecting) {

            // Ignore player input during playback.
            if (nbot::Engine::get().mode() == nbot::Mode::Playing)
                return;

            nbot::Engine::get().onInput(
                m_gameState.m_currentProgress,
                button,
                isPlayer1,
                down
            );
        }

        GJBaseGameLayer::handleButton(
            down, button, isPlayer1
        );
    }

    void processQueuedButtons(float dt, bool clearInputQueue) {
        if (PlayLayer::get()) {
            nbm::Event e{};

            while (nbot::Engine::get().next(
                m_gameState.m_currentProgress, e
            )) {
                g_injecting = true;

                this->handleButton(
                    e.down,
                    e.button,
                    e.player == 1
                );

                g_injecting = false;
            }
        }

        GJBaseGameLayer::processQueuedButtons(
            dt, clearInputQueue
        );
    }
};

class $modify(PlayLayer) {
    void storeCheckpoint(CheckpointObject* checkpoint) {
        if (checkpoint) {
            auto fields = static_cast&lt;NBotCheckpoint*&gt;(
                checkpoint
            )->m_fields.self();

            fields->one.save(m_player1);
            fields->two.save(m_player2);
        }

        PlayLayer::storeCheckpoint(checkpoint);
    }

    void loadFromCheckpoint(CheckpointObject* checkpoint) {
        PlayLayer::loadFromCheckpoint(checkpoint);

        if (checkpoint) {
            auto fields = static_cast&lt;NBotCheckpoint*&gt;(
                checkpoint
            )->m_fields.self();

            fields->one.load(m_player1);
            fields->two.load(m_player2);
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();

        if (m_level)
            nbot::Engine::get().setLevel(
                m_level->m_levelID.value()
            );

        nbot::Engine::get().onReset(
            m_gameState.m_currentProgress
        );
    }

    void levelComplete() {
        nbot::Engine::get().stop();
        PlayLayer::levelComplete();
    }

    void onQuit() {
        closeNBot();
        nbot::Engine::get().stop();
        PlayLayer::onQuit();
    }
};

// Main menu button.
class $modify(NBotMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init())
            return false;

        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(
                CCMenuItemSpriteExtra::create(
                    ButtonSprite::create("nBot"),
                    this,
                    menu_selector(NBotMenuLayer::onNBot)
                )
            );

            menu->updateLayout();
        }

        return true;
    }

    void onNBot(CCObject*) {
        openNBot();
    }
};

// Pause menu button.
class $modify(NBotPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto size = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();

        menu->setPosition({0.f, 0.f});
        menu->setID("nbot-menu"_spr);

        auto button = CCMenuItemSpriteExtra::create(
            CircleButtonSprite::create(
                CCLabelBMFont::create("nBot", "bigFont.fnt"),
                CircleBaseColor::Green,
                CircleBaseSize::Small
            ),
            this,
            menu_selector(NBotPauseLayer::onNBot)
        );

        button->setPosition({
            size.width - 36.f,
            size.height * .47f
        });

        menu->addChild(button);
        this->addChild(menu, 100);
    }

    void onNBot(CCObject*) {
        openNBot();
    }
};
