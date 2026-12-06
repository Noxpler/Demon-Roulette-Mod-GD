#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/general.hpp>
#include <cmath>
#include <Geode/ui/Notification.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/utils/random.hpp>

#include "ui/RoulettePopup.hpp"
#include "manager/RouletteManager.hpp"
#include "manager/LevelOpener.hpp"

using namespace geode::prelude;

namespace {
    SettingNodeV3* findSettingNode(CCNode* root, std::string_view modID, std::string_view key) {
        if (!root) return nullptr;

        if (auto* sn = typeinfo_cast<SettingNodeV3*>(root)) {
            if (auto setting = sn->getSetting()) {
                if (setting->getModID() == modID && setting->getKey() == key) {
                    return sn;
                }
            }
        }

        if (auto* children = root->getChildren()) {
            for (auto* child : CCArrayExt<CCNode*>(children)) {
                if (auto* found = findSettingNode(child, modID, key)) return found;
            }
        }

        return nullptr;
    }

    TextInput* findTextInput(CCNode* root) {
        if (!root) return nullptr;
        if (auto* ti = typeinfo_cast<TextInput*>(root)) return ti;

        if (auto* children = root->getChildren()) {
            for (auto* child : CCArrayExt<CCNode*>(children)) {
                if (auto* found = findTextInput(child)) return found;
            }
        }

        return nullptr;
    }

    void applySeedFromSettings(const std::string& seed) {
        if (auto* node = findSettingNode(CCScene::get(), Mod::get()->getID(), "run-seed")) {
            if (auto* input = findTextInput(node)) {
                input->setString(seed, true);
            }
            node->commit();
        } else {
            Mod::get()->setSettingValue<std::string>("run-seed", seed);
        }

        RouletteManager::get()->syncSettings();
    }
}

// main screen button
class $modify(MyMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto* menubutton = CircleButtonSprite::createWithSpriteFrameName(
            "diffIcon_06_btn_001.png",
            0.9f,
            CircleBaseColor::DarkPurple,
            CircleBaseSize::Medium
        );

        auto* button = CCMenuItemSpriteExtra::create(
            menubutton,
            this,
            menu_selector(MyMenuLayer::onOpenMenu)
        );
        button->setID("open-menu"_spr);

        if (auto* menu = this->getChildByID("right-side-menu")) {
            menu->addChild(button);
            menu->updateLayout();
         } else {
            auto windowSize = CCDirector::get()->getWinSize();
            auto* fallback = CCMenu::create(); // fallback if you dont got node ids installed (made it not required so yea but recommended to have)
            fallback->setPosition({windowSize.width - 28.f, windowSize.height / 2.f});
            fallback->addChild(button);
            this->addChild(fallback);
        }
        return true;
    }

    void onOpenMenu(CCObject*) {
        RoulettePopup::create()->show();
    }
};

// pause menu button
class $modify(MyPauseLayer, PauseLayer) {

    struct Fields {
        bool m_spinning = false;
    };

    void customSetup() {
        PauseLayer::customSetup();

        auto* spr = CircleButtonSprite::createWithSpriteFrameName(
            "diffIcon_06_btn_001.png",
            0.9f,
            CircleBaseColor::DarkPurple,
            CircleBaseSize::Small
        );

        auto* button = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(MyPauseLayer::onOpenMenu)
        );
        button->setID("pause-menu-button"_spr);

        auto* mgr = RouletteManager::get();
        bool canQuickSpin = !mgr->isRouletteFinished() && (!mgr->getActiveTarget() || mgr->canSkip());

        auto* nextSpr = CircleButtonSprite::createWithSpriteFrameName(
            "GJ_playBtn2_001.png",
            0.75f,
            CircleBaseColor::DarkPurple,
            CircleBaseSize::Small
        );
        if (!canQuickSpin) {
            nextSpr->setOpacity(115);
        }

        auto* nextBtn = CCMenuItemSpriteExtra::create(
            nextSpr,
            this,
            menu_selector(MyPauseLayer::onQuickNext)
        );
        nextBtn->setID("pause-next-button"_spr);
        nextBtn->setEnabled(canQuickSpin);

        if (auto* menu = this->getChildByIDRecursive("right-button-menu")) {
            menu->addChild(button);
            menu->addChild(nextBtn);
            menu->updateLayout();
         } else {
            auto windowSize = CCDirector::get()->getWinSize();
            auto* fallback = CCMenu::create(); // fallback if you dont got node ids installed (made it not required so yea but recommended to have)
            fallback->setPosition({0.f, 0.f});
            button->setPosition({windowSize.width - 28.f, windowSize.height / 2.f + 18.f});
            nextBtn->setPosition({windowSize.width - 28.f, windowSize.height / 2.f - 18.f});
            fallback->addChild(button);
            fallback->addChild(nextBtn);
            this->addChild(fallback);
        }
    }

    void onOpenMenu(CCObject*) {
        RoulettePopup::create()->show();
    }

    void onQuickNext(CCObject*) {
        if (m_fields->m_spinning) return;

        auto* mgr = RouletteManager::get();
        if (mgr->isRouletteFinished() || (mgr->getActiveTarget() && !mgr->canSkip())) {
            Notification::create("Cannot roll right now!", NotificationIcon::Warning)->show();

            return;
        }

        m_fields->m_spinning = true;
        Ref<MyPauseLayer> self = this;

        mgr->spin([self](std::optional<DemonEntry> picked) {
            if (!self) return;
            self->m_fields->m_spinning = false;
            if (!self->getParent()) return;

            if (!picked) {
                auto* mgr = RouletteManager::get();
                if (mgr->getActiveTarget() && !mgr->canSkip()) {
                    Notification::create("No skips remaining!", NotificationIcon::Warning)->show();
                } else if (mgr->getRouletteDataCount() == 0) {
                    Notification::create("Failed to load demon list!", NotificationIcon::Error)->show();
                } else {
                    Notification::create("No demons matched your filters!", NotificationIcon::Warning)->show();
                }

                return;
            }

            Notification::create(fmt::format("Rolled #{} {}!", picked->position, picked->name), NotificationIcon::Success)->show();

            LevelOpener::get()->openLevel(picked->levelID);
        });
    }
};

class $modify(MyPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* m_hudLabel = nullptr;
        int m_hudGoal = -1;
        int m_hudStreak = -1;
        std::string m_hudCorner;
        float m_hudScale = -1.f;
        bool m_cheated = false;
        CCObject* m_anticheatObj = nullptr;
        bool m_cheatNotified = false;
        bool m_instantCompleted = false;
        float m_lastPct = 0.f;
        int m_clearedLevelID = 0;
        int m_clearedGoal = 0;
        bool m_goalFeedbackPlayed = false;
        int m_hudShowInfo = -1;
        int m_clearedPos = 0;
        std::string m_clearedName;
        float m_timeAccum = 0.f;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto hud = CCLabelBMFont::create("", "bigFont.fnt");
        hud->setID("goal-hud"_spr);
        hud->setOpacity(200);
        hud->setVisible(false);
        this->m_uiLayer->addChild(hud, 100);
        m_fields->m_hudLabel = hud;

        updateHud();
        return true;
    }

    std::string getCheatReason() {
        if (this->m_ignoreDamage) return "Ignore damage";

        auto* sched = CCDirector::get()->getScheduler();
        if (sched && std::abs(sched->getTimeScale() - 1.f) > 0.01f) {
            return "Speedhack";
        }

        if (m_fields->m_cheated) return "Noclip";
        if (m_fields->m_instantCompleted) return "Instant complete";
        return "";
    }

    void updateHud() {
        auto* hud = m_fields->m_hudLabel;
        if (!hud) return;

        auto* mgr = RouletteManager::get();
        auto& target = mgr->getActiveTarget();
        bool enabled = Mod::get()->getSettingValue<bool>("in-level-hud");

        std::string cheatReason = getCheatReason();
        bool cheated = !cheatReason.empty();

        int levelID = this->m_level ? this->m_level->m_levelID.value() : 0;

        bool activeOnLevel = levelID > 0 && target && levelID == target->levelID;
        if (activeOnLevel) {
            m_fields->m_clearedLevelID = 0;
            m_fields->m_goalFeedbackPlayed = false;
        }

        bool goalReachedOnLevel = levelID > 0 && m_fields->m_clearedLevelID == levelID;
        bool onTarget = activeOnLevel || goalReachedOnLevel;

        bool hiddenMode = this->m_isPracticeMode || this->m_isTestMode || this->m_startPosObject != nullptr;

        if (!enabled || !onTarget || hiddenMode) {
            hud->setVisible(false);
            return;
        }
        hud->setVisible(true);

        std::string corner = Mod::get()->getSettingValue<std::string>("hud-corner");
        float scale = static_cast<float>(Mod::get()->getSettingValue<double>("hud-scale"));

        // only recalculate layout once corner or scale actually changed
        if (corner != m_fields->m_hudCorner || std::abs(scale - m_fields->m_hudScale) > 0.001f) {
            m_fields->m_hudCorner = corner;
            m_fields->m_hudScale = scale;

            auto safe = utils::getSafeAreaRect();
            const float padX = 8.f;
            const float padY = 6.f;

            if (corner == "Top-Right") {
                hud->setAnchorPoint({1.f, 1.f});
                hud->setPosition({safe.origin.x + safe.size.width - padX, safe.origin.y + safe.size.height - padY});
            } else if (corner == "Bottom-Left") {
                hud->setAnchorPoint({0.f, 0.f});
                hud->setPosition({safe.origin.x + padX, safe.origin.y + padY});
            } else if (corner == "Bottom-Right") {
                hud->setAnchorPoint({1.f, 0.f});
                hud->setPosition({safe.origin.x + safe.size.width - padX, safe.origin.y + padY});
            } else {
                hud->setAnchorPoint({0.f, 1.f});
                hud->setPosition({safe.origin.x + padX, safe.origin.y + safe.size.height - padY});
            }

            hud->setAlignment(
                (corner == "Top-Right" || corner == "Bottom-Right")
                    ? kCCTextAlignmentRight
                    : kCCTextAlignmentLeft
            );

            hud->setScale(scale);
        }

        bool showInfo = Mod::get()->getSettingValue<bool>("hud-level-info");
        int showInfoState = showInfo ? 1 : 0;

        if (goalReachedOnLevel) {
            if (m_fields->m_hudGoal != -3 || showInfoState != m_fields->m_hudShowInfo) {
                m_fields->m_hudGoal = -3;
                m_fields->m_hudShowInfo = showInfoState;

                hud->setColor({255, 215, 70}); // gold (deciding between gold and green but green would be {80, 225, 155})
                std::string text = fmt::format("Goal Reached! ({}%) | Streak: {}", m_fields->m_clearedGoal, mgr->getStreak());

                if (showInfo && !m_fields->m_clearedName.empty()) {
                    text = fmt::format("#{} {}\n{}", m_fields->m_clearedPos, m_fields->m_clearedName, text);
                }

                hud->setString(text.c_str());
            }

            return;
        }

        if (cheated) {
            if (m_fields->m_hudGoal != -2) {
                m_fields->m_hudGoal = -2;
                hud->setColor({255, 85, 85});
                hud->setString(fmt::format("Cheats: {}", cheatReason).c_str());
            }

            if (!m_fields->m_cheatNotified) {
                m_fields->m_cheatNotified = true;
                Notification::create(
                    fmt::format("Cheats detected ({})! Roulette progress paused.", cheatReason),
                    NotificationIcon::Warning
                )->show();
            }

            return;
        }
        hud->setColor({255, 255, 255});

        int goal = mgr->getGoalPercent();
        int streak = mgr->getStreak();
        if (goal != m_fields->m_hudGoal || streak != m_fields->m_hudStreak || showInfoState != m_fields->m_hudShowInfo) {
            m_fields->m_hudGoal = goal;
            m_fields->m_hudStreak = streak;
            m_fields->m_hudShowInfo = showInfoState;

            std::string text = fmt::format("Goal: {}% | Streak: {}", goal, streak);

            if (showInfo && target) {
                text = fmt::format("#{} {}\n{}", target->position, target->name, text);
            }
            
            hud->setString(text.c_str());
        }
    }

    void submitProgress(int pct) {
        if (!this->m_level || isUnfairState()) return;

        auto* mgr = RouletteManager::get();

        int id = this->m_level->m_levelID.value();

        auto& target = mgr->getActiveTarget();

        bool wasOnTarget = target && target->levelID == id;
        int prevGoal = mgr->getGoalPercent();
        int prevPos = target ? target->position : 0;
        std::string prevName = target ? target->name : "";

        mgr->reportProgress(id, pct);

        if (wasOnTarget && !mgr->getActiveTarget()) {
            m_fields->m_clearedLevelID = id;
            m_fields->m_clearedGoal = prevGoal;
            m_fields->m_clearedPos = prevPos;
            m_fields->m_clearedName = std::move(prevName);

            if (!m_fields->m_goalFeedbackPlayed) {
                m_fields->m_goalFeedbackPlayed = true;
                if (auto* engine = FMODAudioEngine::sharedEngine()) {
                    // @geode-ignore(unknown-resource)
                    engine->playEffect("achievement_01.ogg");
                }
            }
        }
    }

    void reportCurrent() {
        submitProgress(static_cast<int>(std::clamp(this->getCurrentPercent(), 0.f, 100.f)));
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (
            this->m_started &&
            !this->m_isPracticeMode &&
            !this->m_isTestMode &&
            this->m_startPosObject == nullptr &&
            !this->m_levelEndAnimationStarted
        ) {
            float curPct = std::clamp(this->getCurrentPercent(), 0.f, 100.f);
            if (curPct - m_fields->m_lastPct > 50.f) {
                m_fields->m_instantCompleted = true;
            }
            m_fields->m_lastPct = curPct;

            if (!isUnfairState() && this->m_player1 && !this->m_player1->m_isDead) {
                auto* mgr = RouletteManager::get();
                int id = this->m_level ? this->m_level->m_levelID.value() : 0;

                if (id > 0 && mgr->getActiveTarget() && mgr->getActiveTarget()->levelID == id) {
                    m_fields->m_timeAccum += dt;
                    if (m_fields->m_timeAccum >= 1.f) {
                        int secs = static_cast<int>(m_fields->m_timeAccum);
                        m_fields->m_timeAccum -= static_cast<float>(secs);
                        mgr->addPlayTime(id, secs, false);
                    }
                }
            }
        }

        reportCurrent();
        updateHud();
    }

    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        if (!m_fields->m_anticheatObj) {
            m_fields->m_anticheatObj = obj;
        }

        bool wasDead = player && player->m_isDead;
        PlayLayer::destroyPlayer(player, obj);

        if (
            this->m_started &&
            player == this->m_player1 &&
            !wasDead &&
            !player->m_isDead &&
            obj != this->m_anticheatSpike &&
            obj != m_fields->m_anticheatObj &&
            !m_levelEndAnimationStarted
        ){
            m_fields->m_cheated = true;
        }

        reportCurrent();
    }

    void onQuit() {
        if (this->m_level) {
            int secs = static_cast<int>(m_fields->m_timeAccum);
            m_fields->m_timeAccum = 0.f;
            RouletteManager::get()->addPlayTime(this->m_level->m_levelID.value(), secs, true);
        }

        reportCurrent();
        PlayLayer::onQuit();
    }

    void levelComplete() {
        float curPct = std::clamp(this->getCurrentPercent(), 0.f, 100.f);
        if (
            !this->m_isPracticeMode &&
            !this->m_isTestMode &&
            this->m_startPosObject == nullptr &&
            (!this->m_started || curPct < 95.f || m_fields->m_lastPct < 90.f)
        ) {
            m_fields->m_instantCompleted = true;
        }

        PlayLayer::levelComplete();
        if (!this->m_level || isUnfairState()) {updateHud(); return;}

        submitProgress(100);
        updateHud();
    }

    static void onModify(auto& self) {
        (void)self.setHookPriority("PlayLayer::destroyPlayer", Priority::First);
    }

    bool isUnfairState() {
        return this->m_isPracticeMode
            || this->m_isTestMode
            || this->m_startPosObject != nullptr
            || !getCheatReason().empty();
    }

    void resetLevel() {
        m_fields->m_cheated = false;
        m_fields->m_cheatNotified = false;
        m_fields->m_instantCompleted = false;
        m_fields->m_lastPct = 0.f;
        PlayLayer::resetLevel();

        if (this->m_level && !isUnfairState()) {
            RouletteManager::get()->recordAttempt(this->m_level->m_levelID.value());
        }
    }
};

$on_game(Loaded) {
    listenForKeybindSettingPresses("keybind-open-menu", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;

        auto* scene = CCScene::get();
        if (!scene || typeinfo_cast<CCTransitionScene*>(scene)) return;

        if (auto* existing = scene->getChildByType<RoulettePopup>(0)) {
            existing->onClose(nullptr);
            return;
        }

        if (auto* pl = PlayLayer::get(); pl && !pl->m_isPaused) return;
        RoulettePopup::create()->show();
    });

    ButtonSettingPressedEventV3(Mod::get(), "seed-actions").listen([](std::string_view buttonKey) {
        if (buttonKey == "random") {
            auto num = utils::random::generate<uint32_t>(uint32_t{100000}, uint32_t{1000000});
            std::string seed = fmt::format("DR-{}", num);

            applySeedFromSettings(seed);
            clipboard::write(seed);

            Notification::create(fmt::format("New seed: {} (copied!)", seed), NotificationIcon::Success)->show();

        } else if (buttonKey == "copy") {
            std::string seed;
            if (auto* node = findSettingNode(CCScene::get(), Mod::get()->getID(), "run-seed")) {
                if (auto* input = findTextInput(node)) {
                    seed = utils::string::trim(input->getString());
                }
            }

            if (seed.empty()) {
                seed = utils::string::trim(Mod::get()->getSettingValue<std::string>("run-seed"));
            }

            if (seed.empty()) {
                seed = RouletteManager::get()->getRunSeed();
            }

            if (seed.empty()) {
                Notification::create("No seed set! Click Random first.", NotificationIcon::Warning)->show();
                return;
            }

            clipboard::write(seed);

            Notification::create(fmt::format("Copied seed: {}", seed), NotificationIcon::Success)->show();

        } else if (buttonKey == "paste") {
            auto pasted = utils::string::trim(clipboard::read());

            if (pasted.empty()) {
                Notification::create("Clipboard is empty!", NotificationIcon::Warning)->show();
                return;
            }

            if (pasted.size() > 64) {
                Notification::create("Clipboard text is too long for a seed!", NotificationIcon::Warning)->show();
                return;
            }

            applySeedFromSettings(pasted);

            Notification::create(fmt::format("Pasted seed: {}", pasted), NotificationIcon::Success)->show();
        }
    }).leak();
}