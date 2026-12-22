#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/CheckpointObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <imgui-cocos.hpp>
#include "core.hpp"
#include "nbot_ui.hpp"

#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#endif

using namespace geode::prelude;

static nbot::State g_state;
static bool g_injecting = false;

// ================================
// NEW MENU CONTROLS
// ================================

static void toggleNBotMenu() {
    auto& imgui = ImGuiCocos::get();
    imgui.setVisible(!imgui.isVisible());
}

class NBotMenuControl : public CCLayer {
protected:
#ifdef GEODE_IS_ANDROID
    CCLabelBMFont* m_button = nullptr;
    CCPoint m_touchStart;
    CCPoint m_buttonStart;
    bool m_dragging = false;
#endif

#ifdef GEODE_IS_WINDOWS
    bool m_tabHeld = false;
#endif

    bool init() override {
        if (!CCLayer::init())
            return false;

#ifdef GEODE_IS_ANDROID
        auto size = CCDirector::sharedDirector()->getWinSize();

        m_button = CCLabelBMFont::create(
            "nBot", "bigFont.fnt"
        );

        m_button->setScale(0.55f);
        m_button->setPosition(
            ccp(size.width - 35.f, size.height / 2.f)
        );

        m_button->setOpacity(220);
        this->addChild(m_button);

        this->setTouchEnabled(true);
        this->setTouchPriority(-500);
        this->setTouchMode(kCCTouchesOneByOne);
#endif

        this->scheduleUpdate();
        return true;
    }

public:
    static NBotMenuControl* create() {
        auto ret = new NBotMenuControl();

        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }

        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    void update(float dt) override {
        CCLayer::update(dt);

#ifdef GEODE_IS_WINDOWS
        bool held = (GetAsyncKeyState(VK_TAB) & 0x8000) != 0;

        if (held && !m_tabHeld) {
            toggleNBotMenu();
        }

        m_tabHeld = held;
#endif
    }

#ifdef GEODE_IS_ANDROID
    bool ccTouchBegan(
        CCTouch* touch,
        CCEvent* event
    ) override {
        if (!m_button)
            return false;

        auto pos = touch->getLocation();

        if (!m_button->boundingBox().containsPoint(pos))
            return false;

        m_touchStart = pos;
        m_buttonStart = m_button->getPosition();
        m_dragging = false;

        return true;
    }

    void ccTouchMoved(
        CCTouch* touch,
        CCEvent* event
    ) override {
        auto pos = touch->getLocation();
        auto delta = ccpSub(pos, m_touchStart);

        if (ccpLength(delta) > 8.f)
            m_dragging = true;

        if (m_dragging) {
            auto size =
                CCDirector::sharedDirector()->getWinSize();

            auto next = ccpAdd(m_buttonStart, delta);

            next.x = std::max(
                25.f, std::min(size.width - 25.f, next.x)
            );

            next.y = std::max(
                20.f, std::min(size.height - 20.f, next.y)
            );

            m_button->setPosition(next);
        }
    }

    void ccTouchEnded(
        CCTouch* touch,
        CCEvent* event
    ) override {
        if (!m_dragging)
            toggleNBotMenu();
    }

    void ccTouchCancelled(
        CCTouch* touch,
        CCEvent* event
    ) override {
        m_dragging = false;
    }
#endif
};

static void addMenuControl(CCNode* parent) {
    if (!parent)
        return;

    if (parent->getChildByID("nbot-menu-control"))
        return;

    auto control = NBotMenuControl::create();

    if (control) {
        control->setID("nbot-menu-control");
        parent->addChild(control, 10000);
    }
}

// ================================
// ORIGINAL NBOT CODE
// ================================

static void restartLevel() {
    auto play = PlayLayer::get();

    if (!play)
        return;

    if (auto scene =
        CCDirector::get()->getRunningScene()) {

        if (auto pause =
            scene->getChildByType<PauseLayer>(0)) {
            pause->onResume(nullptr);
        }
    }

    play->resetLevelFromStart();
}

$on_mod(Loaded) {
    nbot::Engine::get().setDirectory(
        std::filesystem::path(
            Mod::get()->getSaveDir().native()
        ) / "macros"
    );

    ImGuiCocos::get().setup([] {}).draw([] {
        nbot::Draw(g_state);

        if (g_state.restart) {
            g_state.restart = false;

            if (PlayLayer::get()) {
                ImGuiCocos::get().setVisible(false);

                queueInMainThread([] {
                    restartLevel();
                });
            }
        }

        if (!g_state.open) {
            g_state.open = true;
            ImGuiCocos::get().setVisible(false);
        }
    });

    ImGuiCocos::get().setVisible(false);
}

struct PlayerSnapshot {
    double yVelocity = 0, xVelocity = 0;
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
    void handleButton(
        bool down,
        int button,
        bool isPlayer1
    ) {
        if (PlayLayer::get() && !g_injecting) {
            if (nbot::Engine::get().mode()
                == nbot::Mode::Playing)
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

    void processQueuedButtons(
        float dt,
        bool clearInputQueue
    ) {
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

class $modify(NBotPlayLayer, PlayLayer) {
    bool init(
        GJGameLevel* level,
        bool useReplay,
        bool dontCreateObjects
    ) {
        if (!PlayLayer::init(
            level, useReplay, dontCreateObjects
        ))
            return false;

        // NEW: Enable menu controls during gameplay.
        addMenuControl(this);

        return true;
    }

    void storeCheckpoint(CheckpointObject* checkpoint) {
        if (checkpoint) {
            auto fields =
                static_cast<NBotCheckpoint*>(checkpoint)
                    ->m_fields.self();

            fields->one.save(m_player1);
            fields->two.save(m_player2);
        }

        PlayLayer::storeCheckpoint(checkpoint);
    }

    void loadFromCheckpoint(CheckpointObject* checkpoint) {
        PlayLayer::loadFromCheckpoint(checkpoint);

        if (checkpoint) {
            auto fields =
                static_cast<NBotCheckpoint*>(checkpoint)
                    ->m_fields.self();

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
        nbot::Engine::get().stop();
        PlayLayer::onQuit();
    }
};

class $modify(NBotMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init())
            return false;

        // NEW: Enable menu controls in main menu.
        addMenuControl(this);

        if (auto menu = this->getChildByID(
            "bottom-menu"
        )) {
            menu->addChild(
                CCMenuItemSpriteExtra::create(
                    ButtonSprite::create("nBot"),
                    this,
                    menu_selector(
                        NBotMenuLayer::onNBot
                    )
                )
            );

            menu->updateLayout();
        }

        return true;
    }

    void onNBot(CCObject*) {
        ImGuiCocos::get().setVisible(true);
    }
};

class $modify(NBotPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        if (auto menu = this->getChildByID(
            "left-button-menu"
        )) {
            auto sprite = CircleButtonSprite::create(
                CCLabelBMFont::create(
                    "nBot", "bigFont.fnt"
                ),
                CircleBaseColor::Green,
                CircleBaseSize::Small
            );

            menu->addChild(
                CCMenuItemSpriteExtra::create(
                    sprite,
                    this,
                    menu_selector(
                        NBotPauseLayer::onNBot
                    )
                )
            );

            menu->updateLayout();
        }
    }

    void onNBot(CCObject*) {
        ImGuiCocos::get().setVisible(true);
    }
};