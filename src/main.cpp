#include "manager/RouletteManager.hpp"
#include "ui/RoulettePopup.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/general.hpp>

#include <cmath>
#include <cstdint>
#include <string>

using namespace cocos2d;
using namespace geode;

namespace {

bool hasSpeedhack() {
    auto* sched = CCDirector::get()->getScheduler();
    return sched && std::abs(sched->getTimeScale() - 1.0f) > 0.01f;
}

CCMenuItemSpriteExtra* makeButton(CCObject* target, SEL_MenuHandler selector, CircleBaseSize size) {
    auto* sprite = CircleButtonSprite::createWithSpriteFrameName(
        "diffIcon_06_btn_001.png", 0.9f, CircleBaseColor::DarkPurple, size
    );
    auto* btn = CCMenuItemSpriteExtra::create(sprite, target, selector);
    btn->setID("demon-roulette-button"_spr);
    return btn;
}

}

class $modify(RoulettePlayLayer, PlayLayer) {
    struct Fields {
        bool m_cheated = false;
        bool m_warnedCheat = false;
        uint64_t m_resetGen = 0;

        CCLabelBMFont* m_hudLabel = nullptr;
        bool m_hudShown = false;
        bool m_hudCheat = false;
        int m_hudGoal = -1;
        int m_hudStreak = -1;
        float m_hudScale = -1.0f;
        std::string m_hudCorner;
    };

    static void onModify(auto& self) {
        (void)self.setHookPriority("PlayLayer::destroyPlayer", Priority::First - 500);
    }

    bool onTargetLevel() const {
        auto* mgr = RouletteManager::get();
        return mgr && mgr->hasActiveTarget() && this->m_level &&
               static_cast<int>(this->m_level->m_levelID.value()) == mgr->getTargetLevelID();
    }

    void updateHud() {
        auto* f = m_fields.self();
        auto* mgr = RouletteManager::get();

        bool show = onTargetLevel() && mgr->isInLevelHudEnabled() &&
                    !this->m_isPracticeMode && !this->m_isTestMode &&
                    this->m_startPosObject == nullptr;

        if (!show) {
            if (f->m_hudLabel && f->m_hudShown) {
                f->m_hudLabel->setVisible(false);
                f->m_hudShown = false;
            }
            return;
        }

        if (!f->m_hudLabel) {
            f->m_hudLabel = CCLabelBMFont::create("", "bigFont.fnt");
            f->m_hudLabel->setID("demon-roulette-goal-hud"_spr);
            f->m_hudLabel->setOpacity(175);
            this->addChild(f->m_hudLabel, 20);
        }

        int goal = mgr->getGoalPercent();
        int streak = mgr->getStreak();
        bool cheated = f->m_cheated;
        if (!f->m_hudShown || cheated != f->m_hudCheat ||
            goal != f->m_hudGoal || streak != f->m_hudStreak) {
            f->m_hudCheat = cheated;
            f->m_hudGoal = goal;
            f->m_hudStreak = streak;

            std::string text = cheated
                ? "Roulette: Cheats Detected"
                : fmt::format("Goal: {}% | Streak: {}", goal, streak);
            f->m_hudLabel->setString(text.c_str());
            f->m_hudLabel->setColor(cheated ? ccColor3B{255, 110, 110} : ccColor3B{255, 255, 255});
        }

        const std::string& corner = mgr->getHudCorner();
        float scale = mgr->getHudScale();
        if (!f->m_hudShown || corner != f->m_hudCorner || scale != f->m_hudScale) {
            f->m_hudCorner = corner;
            f->m_hudScale = scale;
            auto safe = utils::getSafeAreaRect();
            if (corner == "Top-Right") {
                f->m_hudLabel->setAnchorPoint({1.0f, 1.0f});
                f->m_hudLabel->setPosition({safe.origin.x + safe.size.width - 8.0f, safe.origin.y + safe.size.height - 6.0f});
            } else if (corner == "Bottom-Left") {
                f->m_hudLabel->setAnchorPoint({0.0f, 0.0f});
                f->m_hudLabel->setPosition({safe.origin.x + 8.0f, safe.origin.y + 6.0f});
            } else if (corner == "Bottom-Right") {
                f->m_hudLabel->setAnchorPoint({1.0f, 0.0f});
                f->m_hudLabel->setPosition({safe.origin.x + safe.size.width - 8.0f, safe.origin.y + 6.0f});
            } else {
                f->m_hudLabel->setAnchorPoint({0.0f, 1.0f});
                f->m_hudLabel->setPosition({safe.origin.x + 8.0f, safe.origin.y + safe.size.height - 6.0f});
            }
            f->m_hudLabel->setScale(scale);
        }

        if (!f->m_hudShown) {
            f->m_hudLabel->setVisible(true);
            f->m_hudShown = true;
        }
    }

    bool checkCheats() {
        auto* f = m_fields.self();
        if (!f->m_cheated && (this->m_startPosObject != nullptr || hasSpeedhack())) {
            f->m_cheated = true;
        }
        return f->m_cheated;
    }

    void warnCheated() {
        auto* f = m_fields.self();
        if (f->m_warnedCheat || !onTargetLevel()) return;
        f->m_warnedCheat = true;
        Notification::create("Cheats/Speedhack detected! Run ignored.", NotificationIcon::Warning)->show();
    }

    void pushPercent(bool saveNow) {
        if (!onTargetLevel()) return;
        if (this->m_isPracticeMode || this->m_isTestMode || this->m_startPosObject != nullptr) return;
        if (checkCheats()) return;

        auto* mgr = RouletteManager::get();
        int prevGoal = mgr->getGoalPercent();
        int pct = static_cast<int>(this->getCurrentPercent());
        if (mgr->updatePercent(pct, saveNow)) {
            std::string msg = mgr->isRouletteFinished()
                ? fmt::format("100% Roulette Done! Streak: {}", mgr->getStreak())
                : fmt::format("Reached {}%! Next: {}% (Streak {})", prevGoal, mgr->getGoalPercent(), mgr->getStreak());
            Notification::create(msg, NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto* f = m_fields.self();
        f->m_resetGen++;
        f->m_cheated = (this->m_startPosObject != nullptr);
        f->m_warnedCheat = false;
        updateHud();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        bool alive = !this->m_isPracticeMode && !this->m_isTestMode &&
                     !this->m_hasCompletedLevel &&
                     this->m_player1 && !this->m_player1->m_isDead;
        if (alive && !m_fields->m_cheated && checkCheats()) {
            warnCheated();
            updateHud();
            return;
        }
        pushPercent(false);
        updateHud();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        uint64_t genBefore = m_fields->m_resetGen;
        bool anyDead =
            (this->m_player1 && this->m_player1->m_isDead) ||
            (this->m_player2 && this->m_player2->m_isDead);
        bool wasDead = (player && player->m_isDead);
        PlayLayer::destroyPlayer(player, object);

        if (m_fields->m_resetGen != genBefore) {
            return;
        }

        if (!this->m_isPracticeMode && !this->m_isTestMode && !this->m_hasCompletedLevel &&
            !anyDead && player && !wasDead && !player->m_isDead &&
            (player == this->m_player1 || player == this->m_player2) &&
            object != nullptr && object != this->m_anticheatSpike) {
            m_fields->m_cheated = true;
            warnCheated();
            return;
        }
        pushPercent(true);
    }

    void onQuit() {
        if (!this->m_isPracticeMode && !this->m_isTestMode &&
            this->m_player1 && !this->m_player1->m_isDead) {
            pushPercent(true);
        } else {
            RouletteManager::get()->flushSave();
        }
        PlayLayer::onQuit();
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        if (!onTargetLevel()) return;

        if (this->m_isPracticeMode) {
            Notification::create("Practice mode doesn't count!", NotificationIcon::Warning)->show();
            return;
        }
        if (this->m_isTestMode || this->getCurrentPercent() < 100.0f) return;
        if (this->m_player1 && this->m_player1->m_isDead) return;
        if (this->m_level->m_twoPlayerMode && this->m_player2 && this->m_player2->m_isDead) return;

        if (checkCheats()) {
            warnCheated();
            return;
        }

        auto* mgr = RouletteManager::get();
        mgr->completeTarget();

        std::string msg = mgr->isRouletteFinished()
            ? fmt::format("100% Roulette Done! Streak: {}", mgr->getStreak())
            : fmt::format("Demon Complete! Streak: {}", mgr->getStreak());
        Notification::create(msg, NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
    }
};

class $modify(RouletteMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto* rightMenu = this->getChildByID("right-side-menu");
        if (!rightMenu) {
            rightMenu = CCMenu::create();
            rightMenu->setPosition({CCDirector::get()->getWinSize().width - 30.0f, CCDirector::get()->getWinSize().height / 2.0f});
            this->addChild(rightMenu);
        }

        rightMenu->addChild(makeButton(this, menu_selector(RouletteMenuLayer::onDemonRoulette), CircleBaseSize::Medium));
        rightMenu->updateLayout();
        return true;
    }

    void onDemonRoulette(CCObject*) {
        RoulettePopup::create()->show();
    }
};

class $modify(RoulettePauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto* btn = makeButton(this, menu_selector(RoulettePauseLayer::onDemonRoulette), CircleBaseSize::Small);
        auto* targetMenu = this->getChildByID("right-button-menu");
        if (!targetMenu) targetMenu = this->getChildByID("left-button-menu");

        if (targetMenu) {
            targetMenu->addChild(btn);
            targetMenu->updateLayout();
        } else {
            auto win = CCDirector::get()->getWinSize();
            auto* menu = CCMenu::create();
            menu->setID("demon-roulette-pause-menu"_spr);
            menu->setPosition(CCPointZero);
            btn->setPosition({win.width - 36.0f, 45.0f});
            menu->addChild(btn);
            this->addChild(menu, 10);
        }
    }

    void onDemonRoulette(CCObject*) {
        if (auto* pl = static_cast<RoulettePlayLayer*>(PlayLayer::get())) {
            pl->pushPercent(true);
        }
        RoulettePopup::create()->show();
    }
};
