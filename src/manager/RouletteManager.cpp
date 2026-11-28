#include "RouletteManager.hpp"
#include "DemonApi.hpp"
#include <Geode/loader/Log.hpp>
#include <Geode/utils/random.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>
#include "RunSave.hpp"
#include <Geode/loader/SettingV3.hpp>
#include <Geode/loader/Mod.hpp>

using namespace geode::prelude;

RouletteManager* RouletteManager::get() {
    static RouletteManager instance;
    return &instance;
}

RouletteManager::RouletteManager() {
    m_run = Mod::get()->getSavedValue<RunState>("active_run", {}); // loads saved + active run when the manager starts/initializes
}

RouletteManager::~RouletteManager() {
    saveActiveRun();
}

void RouletteManager::saveActiveRun() {
    Mod::get()->setSavedValue("active_run", m_run);
}

void RouletteManager::fetchRouletteData(std::function<void(bool ok)> callback, bool forceRefresh) {
    if (m_isFetching) {
        log::warn("Already fetching roulette data");
        if (callback) callback(false);
        return;
    }
    m_isFetching = true;

    DemonApi::get()->fetchJson("https://api.aredl.net/v2/api/aredl/levels", "aredl_cache.json", forceRefresh, [this, callback = std::move(callback)](std::optional<matjson::Value> json) { // AREDL API
        m_isFetching = false;
        if (!json) {
            log::warn("Failed to fetch roulette data");
            if (callback) callback(false);
            return;
        }

        auto arr = json->asArray();
        if (arr.isErr()) {
            log::warn("Invalid roulette data: not an array");
            if (callback) callback(false);
            return;
        }

        m_rouletteData.clear();
        for (const auto& item : arr.unwrap()) {

            DemonEntry data;
            data.name = item["name"].asString().unwrapOr("Unknown");
            data.position = item["position"].as<int>().unwrapOr(0);
            data.levelID = item["level_id"].as<int>().unwrapOr(0);
            data.twoPlayer = item["two_player"].as<bool>().unwrapOr(false);
            data.source = "AREDL";
            if (data.levelID != 0) {
                m_rouletteData.push_back(std::move(data));
            }
        }

            log::info("Loaded {} AREDL demons", m_rouletteData.size());


        if (callback) callback(!m_rouletteData.empty());
    });
}

void RouletteManager::spin(std::function<void(std::optional<DemonEntry>)> onDone) {
    auto pick = [this, onDone]() {
        int previousID = m_run.activeTarget ? m_run.activeTarget->levelID : 0;        
        std::vector<const DemonEntry*> pool;

        for (const auto& e : m_rouletteData) {
            if (e.levelID > 0 && e.levelID != previousID) pool.push_back(&e);
        }

        if (pool.empty()) {
            for (const auto& e : m_rouletteData) pool.push_back(&e);
        }

        if (pool.empty()) {
            if (onDone) onDone(std::nullopt);
            return;
        }

        m_run.activeTarget = *pool[utils::random::generate<size_t>(0, pool.size())];
        m_run.currentPercent = 0;

        saveActiveRun();

        if (onDone) onDone(m_run.activeTarget);
    };    

    if (!m_rouletteData.empty()) {
        pick();
        return;
    };

    fetchRouletteData([pick, onDone](bool ok) {
        if (!ok) {
            if (onDone) onDone(std::nullopt); return;
        }
        pick();
    });
}

int RouletteManager::getGoalPercent() const {
    if (Mod::get()->getSettingValue<std::string>("progression-mode") == "% At A Time") {
        return std::clamp(m_run.requiredPercent, 1, 100);
    }
    return 100;
}

void RouletteManager::reportProgress(int levelID, int percent) {
    if (!m_run.activeTarget || m_run.activeTarget->levelID != levelID) return;

    int pct = std::clamp(percent, 0, 100);
    if (pct > m_run.currentPercent) {
        m_run.currentPercent = pct;

        saveActiveRun();
    }

    int goal = getGoalPercent();
    if (pct < goal) return;

    std::string demonName = m_run.activeTarget->name;
    m_run.activeTarget.reset();
    m_run.currentPercent = 0;
    m_run.streak++;
    m_run.bestStreak = std::max(m_run.bestStreak, m_run.streak);

    bool percentMode = Mod::get()->getSettingValue<std::string>("progression-mode") == "% At A Time";
    if (percentMode) {
        int oldGoal = goal;
        if (oldGoal >= 100) {
            m_run.rouletteFinished = true;
            Notification::create(fmt::format("Completed 100% Demon Roulette on {}!", demonName), NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
        } else {
            m_run.requiredPercent = oldGoal + 1;
            Notification::create(fmt::format("Reached {}%! Next: {}%", oldGoal, m_run.requiredPercent), NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
        }

        } else {
            Notification::create(fmt::format("Cleared {}! Streak: {}", demonName, m_run.streak), NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
    }

    saveActiveRun();
}

void RouletteManager::stopRun() {
    m_run.activeTarget.reset();
    m_run.currentPercent = 0;
    m_run.streak = 0;
    m_run.requiredPercent = 1;
    m_run.rouletteFinished = false;
    saveActiveRun();
}

void RouletteManager::saveManualSnapshot() {
    Mod::get()->setSavedValue("manual_save", m_run);
}

bool RouletteManager::hasSavedRun() const {
    return Mod::get()->hasSavedValue("manual_save");
}

bool RouletteManager::loadManualSnapshot() {
    if (!hasSavedRun()) return false;
    m_run = Mod::get()->getSavedValue<RunState>("manual_save", {});
    saveActiveRun();
    return true;
}

void RouletteManager::restartRun() {
    int keepBest = m_run.bestStreak;
    m_run = RunState{};
    m_run.bestStreak = keepBest;
    saveActiveRun();
}