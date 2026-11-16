#include "manager/RouletteManager.hpp"
#include "ui/RoulettePopup.hpp"

#include <Geode/Geode.hpp>
#include <Geode/loader/Event.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/utils/general.hpp>
#include <matjson.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifdef GEODE_IS_WINDOWS
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <Windows.h>
#endif

using namespace cocos2d;
using namespace geode;

namespace eclipse {
    struct HackingModule {
        std::string_view name;
        enum class State {
            Enabled,
            Tripped
        } state = State::Enabled;
    };
}

namespace eclipse::__internal__ {
    constexpr size_t API_VERSION = 1;

    struct VTable {
        bool(*Config_getBool)(std::string_view, bool const&) = nullptr;
        int(*Config_getInt)(std::string_view, int const&) = nullptr;
        double(*Config_getDouble)(std::string_view, double const&) = nullptr;
        std::string(*Config_getString)(std::string_view, std::string const&) = nullptr;
        std::string_view(*Config_getStringView)(std::string_view, std::string_view const&) = nullptr;
        bool(*Config_getBoolInternal)(std::string_view, bool const&) = nullptr;
        int(*Config_getIntInternal)(std::string_view, int const&) = nullptr;
        double(*Config_getDoubleInternal)(std::string_view, double const&) = nullptr;
        std::string(*Config_getStringInternal)(std::string_view, std::string const&) = nullptr;
        std::string_view(*Config_getStringViewInternal)(std::string_view, std::string_view const&) = nullptr;

        void(*Config_setBool)(std::string_view, bool) = nullptr;
        void(*Config_setInt)(std::string_view, int) = nullptr;
        void(*Config_setDouble)(std::string_view, double) = nullptr;
        void(*Config_setString)(std::string_view, std::string) = nullptr;
        void(*Config_setStringView)(std::string_view, std::string_view) = nullptr;
        void(*Config_setBoolInternal)(std::string_view, bool) = nullptr;
        void(*Config_setIntInternal)(std::string_view, int) = nullptr;
        void(*Config_setDoubleInternal)(std::string_view, double) = nullptr;
        void(*Config_setStringInternal)(std::string_view, std::string) = nullptr;
        void(*Config_setStringViewInternal)(std::string_view, std::string_view) = nullptr;

        std::string(*FormatRiftString)(std::string_view) = nullptr;
        geode::Result<std::nullptr_t>(*GetRiftVariableNull)(std::string_view) = nullptr;
        geode::Result<bool>(*GetRiftVariableBool)(std::string_view) = nullptr;
        geode::Result<int64_t>(*GetRiftVariableInt)(std::string_view) = nullptr;
        geode::Result<double>(*GetRiftVariableDouble)(std::string_view) = nullptr;
        geode::Result<std::string>(*GetRiftVariableString)(std::string_view) = nullptr;
        geode::Result<matjson::Value>(*GetRiftVariableObject)(std::string_view) = nullptr;
        void(*SetRiftVariableNull)(std::string, std::nullptr_t) = nullptr;
        void(*SetRiftVariableBool)(std::string, bool) = nullptr;
        void(*SetRiftVariableInt)(std::string, int64_t) = nullptr;
        void(*SetRiftVariableDouble)(std::string, double) = nullptr;
        void(*SetRiftVariableString)(std::string, std::string) = nullptr;
        void(*SetRiftVariableObject)(std::string, matjson::Value) = nullptr;

        void(*RegisterCheat)(std::string, geode::Function<bool()>) = nullptr;
        geode::Result<>(*LoadReplay)(std::filesystem::path const&) = nullptr;
        geode::Result<>(*LoadReplayFromData)(std::span<uint8_t>) = nullptr;
        bool(*CheckCheatsEnabled)() = nullptr;
        bool(*CheckCheatedInAttempt)() = nullptr;
        std::vector<HackingModule>(*GetHackingModules)() = nullptr;

        void(*CreateMenuTab)(std::string_view) = nullptr;
        size_t(*CreateLabel)(std::string_view, std::string) = nullptr;
        size_t(*CreateToggle)(std::string_view, std::string, std::string, geode::Function<void(bool)>) = nullptr;
        size_t(*CreateInputFloat)(std::string_view, std::string, std::string, geode::Function<void(float)>) = nullptr;
        size_t(*CreateButton)(std::string_view, std::string, geode::Function<void()>) = nullptr;
        void(*SetComponentDescription)(size_t, std::string) = nullptr;
        void(*SetLabelText)(size_t, std::string) = nullptr;
        void(*SetInputFloatParams)(size_t, std::optional<float>, std::optional<float>, std::optional<std::string>) = nullptr;
    };

    struct FetchVTableEvent : geode::Event<FetchVTableEvent, bool(VTable&, size_t)> {
        using Event::Event;
    };
}

namespace {

#ifdef GEODE_IS_WINDOWS
template <typename Fn>
Fn resolveExport(char const* moduleName, char const* symbolName) {
    HMODULE mod = GetModuleHandleA(moduleName);
    if (!mod) return nullptr;
    return reinterpret_cast<Fn>(GetProcAddress(mod, symbolName));
}
#endif

std::optional<std::string> detectMegaHackCheat() {
#ifdef GEODE_IS_WINDOWS
    if (!Loader::get()->isModLoaded("absolllute.megahack")) {
        return std::nullopt;
    }

    using BoolFn = bool(*)();
    static BoolFn fnAreCheats = nullptr;
    static BoolFn fnHasCheated = nullptr;
    if (!fnAreCheats) {
        fnAreCheats = resolveExport<BoolFn>(
            "absolllute.megahack.dll", "?areCheatsEnabled@safe_mode@utils@mega@@YA_NXZ"
        );
    }
    if (!fnHasCheated) {
        fnHasCheated = resolveExport<BoolFn>(
            "absolllute.megahack.dll", "?hasCheatedInAttempt@safe_mode@utils@mega@@YA_NXZ"
        );
    }

    if (fnAreCheats && fnAreCheats()) return std::string("MegaHack active cheats");
    if (fnHasCheated && fnHasCheated()) return std::string("MegaHack cheated in attempt");
#endif
    return std::nullopt;
}

std::optional<std::string> detectEclipseCheat() {
    if (!Loader::get()->isModLoaded("eclipse.eclipse-menu")) {
        return std::nullopt;
    }

    static eclipse::__internal__::VTable vtable{};
    static bool fetched = false;
    if (!fetched) {
        fetched = eclipse::__internal__::FetchVTableEvent().send(vtable, eclipse::__internal__::API_VERSION);
    }
    if (fetched) {
        if (vtable.CheckCheatsEnabled && vtable.CheckCheatsEnabled()) {
            if (vtable.GetHackingModules) {
                auto mods = vtable.GetHackingModules();
                if (!mods.empty()) {
                    return fmt::format("Eclipse module: {}", mods.front().name);
                }
            }
            return std::string("Eclipse active cheats");
        }
        if (vtable.CheckCheatedInAttempt && vtable.CheckCheatedInAttempt()) {
            return std::string("Eclipse cheated in attempt");
        }
        if (vtable.Config_getBool) {
            bool defaultFalse = false;
            if (vtable.Config_getBool("player.noclip", defaultFalse)) {
                return std::string("Eclipse noclip");
            }
            if (vtable.Config_getBool("global.speedhack.toggle", defaultFalse) && vtable.Config_getDouble) {
                double defaultSpeed = 1.0;
                if (std::abs(vtable.Config_getDouble("global.speedhack", defaultSpeed) - 1.0) > 0.01) {
                    return std::string("Eclipse speedhack");
                }
            }
        }
    }

    return std::nullopt;
}

bool isSpeedhackActive() {
    if (auto* dir = CCDirector::get()) {
        if (auto* sched = dir->getScheduler()) {
            if (std::abs(sched->getTimeScale() - 1.0f) > 0.01f) {
                return true;
            }
        }
    }
    return false;
}

std::optional<std::string> detectExternalCheats() {
    if (auto r = detectMegaHackCheat()) return r;
    if (auto r = detectEclipseCheat()) return r;
    if (isSpeedhackActive()) return std::string("Scheduler speedhack");
    return std::nullopt;
}

CCMenuItemSpriteExtra* createRouletteButton(CCObject* target, SEL_MenuHandler selector, CircleBaseSize size) {
    auto* cache = CCSpriteFrameCache::sharedSpriteFrameCache();
    char const* frameName = cache->spriteFrameByName("diffIcon_06_btn_001.png")
        ? "diffIcon_06_btn_001.png"
        : "GJ_demonIcon_001.png";

    CCNode* sprite = nullptr;
    if (cache->spriteFrameByName(frameName)) {
        sprite = CircleButtonSprite::createWithSpriteFrameName(
            frameName, 0.9f, CircleBaseColor::DarkPurple, size
        );
    }
    if (!sprite) {
        sprite = CCSprite::create("GJ_button_01.png");
    }

    auto* btn = CCMenuItemSpriteExtra::create(sprite, target, selector);
    btn->setID("demon-roulette-button"_spr);
    return btn;
}

} // namespace

class $modify(RoulettePlayLayer, PlayLayer) {
    struct Fields {
        bool m_cheatedThisAttempt = false;
        bool m_cheatNotifiedThisAttempt = false;
        uint64_t m_attemptGeneration = 0;
        std::string m_cheatReason;
        CCLabelBMFont* m_goalHudLabel = nullptr;
        std::string m_lastHudText;
    };

    static void onModify(auto& self) {
        (void)self.setHookPriority("PlayLayer::destroyPlayer", Priority::First - 500);
    }

    void updateGoalHud() {
        auto* f = m_fields.self();
        auto* mgr = RouletteManager::get();

        bool isTargetLevel = mgr && mgr->hasActiveTarget() && this->m_level &&
                             static_cast<int>(this->m_level->m_levelID.value()) == mgr->getTargetLevelID();
        bool show = isTargetLevel && mgr->isInLevelHudEnabled() &&
                    !this->m_isPracticeMode && !this->m_isTestMode &&
                    this->m_startPosObject == nullptr;

        if (!show) {
            if (f->m_goalHudLabel) {
                f->m_goalHudLabel->setVisible(false);
            }
            return;
        }

        if (!f->m_goalHudLabel) {
            f->m_goalHudLabel = CCLabelBMFont::create("", "bigFont.fnt");
            f->m_goalHudLabel->setID("demon-roulette-goal-hud"_spr);
            f->m_goalHudLabel->setOpacity(175);
            this->addChild(f->m_goalHudLabel, 20);
        }

        auto safe = utils::getSafeAreaRect();
        const std::string& corner = mgr->getHudCorner();
        if (corner == "Top-Right") {
            f->m_goalHudLabel->setAnchorPoint(ccp(1.0f, 1.0f));
            f->m_goalHudLabel->setPosition(ccp(safe.origin.x + safe.size.width - 8.0f, safe.origin.y + safe.size.height - 6.0f));
        } else if (corner == "Bottom-Left") {
            f->m_goalHudLabel->setAnchorPoint(ccp(0.0f, 0.0f));
            f->m_goalHudLabel->setPosition(ccp(safe.origin.x + 8.0f, safe.origin.y + 6.0f));
        } else if (corner == "Bottom-Right") {
            f->m_goalHudLabel->setAnchorPoint(ccp(1.0f, 0.0f));
            f->m_goalHudLabel->setPosition(ccp(safe.origin.x + safe.size.width - 8.0f, safe.origin.y + 6.0f));
        } else {
            f->m_goalHudLabel->setAnchorPoint(ccp(0.0f, 1.0f));
            f->m_goalHudLabel->setPosition(ccp(safe.origin.x + 8.0f, safe.origin.y + safe.size.height - 6.0f));
        }
        f->m_goalHudLabel->setScale(mgr->getHudScale());

        std::string text = f->m_cheatedThisAttempt
            ? "Roulette: Cheats Detected"
            : fmt::format("Goal: {}% | Streak: {}", mgr->getGoalPercent(), mgr->getStreak());

        if (text != f->m_lastHudText) {
            f->m_lastHudText = text;
            f->m_goalHudLabel->setString(text.c_str());
        }
        f->m_goalHudLabel->setColor(
            f->m_cheatedThisAttempt ? ccc3(255, 110, 110) : ccc3(255, 255, 255)
        );
        f->m_goalHudLabel->setVisible(true);
    }

    bool checkAndLatchAttemptCheat() {
        auto* f = m_fields.self();
        if (!f->m_cheatedThisAttempt) {
            if (this->m_startPosObject != nullptr) {
                f->m_cheatedThisAttempt = true;
                f->m_cheatReason = "StartPos active";
            } else if (auto reason = detectExternalCheats()) {
                f->m_cheatedThisAttempt = true;
                f->m_cheatReason = *reason;
            }
        }
        return f->m_cheatedThisAttempt;
    }

    void notifyCheatOnceIfTarget() {
        auto* f = m_fields.self();
        if (f->m_cheatNotifiedThisAttempt) return;
        auto* mgr = RouletteManager::get();
        if (!mgr || !mgr->hasActiveTarget() || !this->m_level) return;
        if (static_cast<int>(this->m_level->m_levelID.value()) != mgr->getTargetLevelID()) return;

        f->m_cheatNotifiedThisAttempt = true;
        if (!f->m_cheatReason.empty()) {
            log::warn("Demon Roulette cheat check triggered: {}", f->m_cheatReason);
        }
        Notification::create("Cheats/Speedhack detected! Run ignored.", NotificationIcon::Warning)->show();
    }

    void syncAttemptProgress() {
        auto* mgr = RouletteManager::get();
        if (!mgr || !mgr->hasActiveTarget()) return;
        if (this->m_isPracticeMode || this->m_isTestMode || this->m_startPosObject != nullptr) return;
        if (!this->m_level) return;
        if (static_cast<int>(this->m_level->m_levelID.value()) != mgr->getTargetLevelID()) return;

        if (checkAndLatchAttemptCheat()) {
            return;
        }

        int prevGoal = mgr->getGoalPercent();
        int pct = static_cast<int>(this->getCurrentPercent());
        if (pct > mgr->getCurrentPercent() && mgr->reportAttemptProgress(pct)) {
            std::string msg = mgr->isRouletteFinished()
                ? fmt::format("100% Roulette Done! Streak: {}", mgr->getStreak())
                : fmt::format(
                    "Reached {}%! Next: {}% (Streak {})",
                    prevGoal,
                    mgr->getGoalPercent(),
                    mgr->getStreak()
                );
            Notification::create(msg, NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto* f = m_fields.self();
        f->m_attemptGeneration++;
        f->m_cheatedThisAttempt = (this->m_startPosObject != nullptr);
        f->m_cheatNotifiedThisAttempt = false;
        f->m_cheatReason = f->m_cheatedThisAttempt ? "StartPos active" : "";
        updateGoalHud();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        bool aliveNormal = !this->m_isPracticeMode && !this->m_isTestMode &&
                           !this->m_hasCompletedLevel &&
                           this->m_player1 && !this->m_player1->m_isDead;
        if (aliveNormal && !m_fields->m_cheatedThisAttempt) {
            if (checkAndLatchAttemptCheat()) {
                notifyCheatOnceIfTarget();
                updateGoalHud();
                return;
            }
        }
        syncAttemptProgress();
        updateGoalHud();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        uint64_t genBefore = m_fields->m_attemptGeneration;
        bool someoneAlreadyDead =
            (this->m_player1 && this->m_player1->m_isDead) ||
            (this->m_player2 && this->m_player2->m_isDead);
        bool wasDead = (player && player->m_isDead);
        PlayLayer::destroyPlayer(player, object);

        if (m_fields->m_attemptGeneration != genBefore) {
            return;
        }

        if (!this->m_isPracticeMode && !this->m_isTestMode && !this->m_hasCompletedLevel &&
            !someoneAlreadyDead && player && !wasDead && !player->m_isDead &&
            (player == this->m_player1 || player == this->m_player2) &&
            object != nullptr && object != this->m_anticheatSpike) {
            m_fields->m_cheatedThisAttempt = true;
            m_fields->m_cheatReason = "Ignored hazard (noclip)";
            notifyCheatOnceIfTarget();
            return;
        }
        syncAttemptProgress();
    }

    void onQuit() {
        if (!this->m_isPracticeMode && !this->m_isTestMode &&
            this->m_player1 && !this->m_player1->m_isDead) {
            syncAttemptProgress();
        }
        PlayLayer::onQuit();
    }

    void levelComplete() {
        PlayLayer::levelComplete();

        auto* mgr = RouletteManager::get();
        if (!mgr->hasActiveTarget()) return;

        int targetID = mgr->getTargetLevelID();
        if (this->m_level == nullptr || static_cast<int>(this->m_level->m_levelID.value()) != targetID) {
            return;
        }

        if (this->m_isPracticeMode) {
            Notification::create("Practice mode doesn't count!", NotificationIcon::Warning)->show();
            return;
        }

        if (this->m_isTestMode) {
            return;
        }

        if (this->m_player1 && this->m_player1->m_isDead) {
            return;
        }
        if (this->m_level->m_twoPlayerMode && this->m_player2 && this->m_player2->m_isDead) {
            return;
        }

        if (this->getCurrentPercent() < 100.0f) {
            return;
        }

        if (checkAndLatchAttemptCheat()) {
            notifyCheatOnceIfTarget();
            return;
        }

        mgr->onLevelCompletedSuccessfully();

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
            rightMenu->setPosition(ccp(
                CCDirector::get()->getWinSize().width - 30.0f,
                CCDirector::get()->getWinSize().height / 2.0f
            ));
            this->addChild(rightMenu);
        }

        auto* btn = createRouletteButton(
            this,
            menu_selector(RouletteMenuLayer::onDemonRoulette),
            CircleBaseSize::Medium
        );
        rightMenu->addChild(btn);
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

        auto* btn = createRouletteButton(
            this,
            menu_selector(RoulettePauseLayer::onDemonRoulette),
            CircleBaseSize::Small
        );

        auto* targetMenu = this->getChildByID("right-button-menu");
        if (!targetMenu) {
            targetMenu = this->getChildByID("left-button-menu");
        }

        if (targetMenu) {
            targetMenu->addChild(btn);
            targetMenu->updateLayout();
        } else {
            auto win = CCDirector::get()->getWinSize();
            auto* fallbackMenu = CCMenu::create();
            fallbackMenu->setID("demon-roulette-pause-menu"_spr);
            fallbackMenu->setPosition(CCPointZero);
            btn->setPosition(ccp(win.width - 36.0f, 45.0f));
            fallbackMenu->addChild(btn);
            this->addChild(fallbackMenu, 10);
        }
    }

    void onDemonRoulette(CCObject*) {
        if (auto* pl = static_cast<RoulettePlayLayer*>(PlayLayer::get())) {
            pl->syncAttemptProgress();
        }
        RoulettePopup::create()->show();
    }
};
