#include "RouletteManager.hpp"
#include "DemonApi.hpp"
#include <Geode/loader/Log.hpp>
#include <Geode/utils/random.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>
#include "RunSave.hpp"
#include <Geode/loader/SettingV3.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/utils/string.hpp>
#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/utils/general.hpp>
#include <ctime>
#include <cstdint>
#include <unordered_set>

using namespace geode::prelude;

// fixed so all oses get the same set of levels for the same seed cuz before it was not the same cross platforms
namespace {
    uint64_t hashSeed(std::string& seed, int rollIndex) {
        uint64_t h = 14695981039346656037ULL;
        for (char c : seed) {
            h ^= static_cast<uint64_t>(c);
            h *= 1099511628211ULL;
        }
        h ^= static_cast<uint64_t>(static_cast<uint32_t>(rollIndex)) + 0x9e3779b97f4a7c15ULL;
        return h;
    }

    std::string formatDuration(int totalSec) {
        totalSec = std::max(0, totalSec);
        int h = totalSec / 3600;
        int m = (totalSec % 3600) / 60;
        int s = totalSec % 60;

        if (h > 0) return fmt::format("{}h {:02d}m {:02d}s", h, m, s);
        if (m > 0) return fmt::format("{}m {:02d}s", m, s);
        return fmt::format("{}s", s);
    }
}

RouletteManager* RouletteManager::get() {
    static RouletteManager instance;
    return &instance;
}

RouletteManager::RouletteManager() {
    syncSettings();
    listenForAllSettingChanges([this](std::string_view, std::shared_ptr<SettingV3>) {
        syncSettings();
    });

    m_run = Mod::get()->getSavedValue<RunState>("active_run", {}); // loads saved + active run when the manager starts/initializes
}

RouletteManager::~RouletteManager() {
    saveActiveRun();
}

void RouletteManager::saveActiveRun() {
    Mod::get()->setSavedValue("active_run", m_run);
}

void RouletteManager::syncSettings() {
    auto* mod = Mod::get();
    m_source = mod->getSettingValue<std::string>("source");
    m_progressionMode = mod->getSettingValue<std::string>("progression-mode");
    m_strictMode = mod->getSettingValue<bool>("strict-mode");

    m_includeTwoPlayer = mod->getSettingValue<bool>("include-two-player");
    m_excludeCompleted = mod->getSettingValue<bool>("exclude-completed");
    m_noRepeatPool = mod->getSettingValue<bool>("no-repeat-pool");

    m_maxSkips = std::max(0, static_cast<int>(mod->getSettingValue<int64_t>("max-skips")));
    m_percentStart = std::clamp(static_cast<int>(mod->getSettingValue<int64_t>("percent-start")), 1, 100);
    m_percentStep = std::clamp(static_cast<int>(mod->getSettingValue<int64_t>("percent-step")), 1, 50);

    if (!m_run.activeTarget && m_run.streak == 0 && !m_run.rouletteFinished) {
        m_run.requiredPercent = m_percentStart;
    }

    if (mod->getSettingValue<bool>("use-custom-range")) {
        m_allLevels = false;

        int a = static_cast<int>(mod->getSettingValue<int64_t>("range-start"));
        int b = static_cast<int>(mod->getSettingValue<int64_t>("range-end"));

        m_rangeStart = std::min(a, b);
        m_rangeEnd = std::max(a, b);
    } else {
        auto preset = mod->getSettingValue<std::string>("rank-preset");
        m_allLevels = false;

        if (preset == "Main List (#1-75)") { m_rangeStart = 1; m_rangeEnd = 75;} // main list
        else if (preset == "Extended List (#76-150)") { m_rangeStart = 76; m_rangeEnd = 150;} // extended list
        else if (preset == "Top 150 (#1-150)") { m_rangeStart = 1; m_rangeEnd = 150;} // main + extended list
        else if (preset == "Legacy (#151+)") { m_rangeStart = 151; m_rangeEnd = 100000;} // legacy list (for aredl all levels out of top 150)
        else { m_allLevels = true; }
    }
}

bool RouletteManager::canSkip() const {
    if (!m_run.activeTarget.has_value()) return true;
    if (m_strictMode) return false;
    if (m_maxSkips > 0 && m_run.skipsUsed >= m_maxSkips) return false;
    return true;
}

void RouletteManager::fetchRouletteData(std::function<void(bool ok)> callback, bool forceRefresh) {
    if (m_isFetching) {
        log::warn("Already fetching roulette data");
        if (callback) callback(false);
        return;
    }
    m_isFetching = true;

        std::string src = getRunSource();

        auto onLoaded = [this, src, callback = std::move(callback)](std::optional<matjson::Value> json) mutable {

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
            data.source = src;
            data.creator = item["publisher"]["name"].asString().unwrapOr("");
            if (data.levelID != 0) {
                m_rouletteData.push_back(std::move(data));
            }
        }

            m_loadedSource = src;

            std::sort(m_rouletteData.begin(), m_rouletteData.end(), [](const DemonEntry& a, const DemonEntry& b) {
                return a.position != b.position ? a.position < b.position : a.levelID < b.levelID;
            });

            log::info("Loaded {} {} demons", m_rouletteData.size(), src);
            if (callback) callback(!m_rouletteData.empty());
    };

    if (src == "Pointercrate") {
        DemonApi::get()->fetchPagedJson(
            "https://pointercrate.com/api/v2/demons/listed/",
            100,
            15,
            "pointercrate_cache.json",
            forceRefresh,
            std::move(onLoaded)
        );
    } else {
        DemonApi::get()->fetchJson(
            "https://api.aredl.net/v2/api/aredl/levels",
            "aredl_cache.json",
            forceRefresh,
            std::move(onLoaded)
        );
    }
}

void RouletteManager::spin(std::function<void(std::optional<DemonEntry>)> onDone) {
    auto pick = [this, onDone]() {
        int previousID = m_run.activeTarget ? m_run.activeTarget->levelID : 0;

        auto* glm = GameLevelManager::sharedState();
        std::vector<const DemonEntry*> pool;

        m_leftCard.reset();
        m_rightCard.reset();

        if (m_run.activeTarget && !canSkip()) {
            if (onDone) onDone(std::nullopt);
            return;
        }

        bool isSkip = m_run.activeTarget.has_value();
        if (!isSkip && m_run.streak == 0 && !m_run.rouletteFinished) {
            m_run.requiredPercent = m_percentStart;
        }

        if (!isSkip && m_run.streak == 0 && !m_run.rouletteFinished) {
            m_run.requiredPercent = m_percentStart;
            m_run.source = m_source;
            m_run.mode = m_progressionMode;
        }

        std::unordered_set<int> clearedIDs;
        if (m_noRepeatPool) {
            for (const auto& c : m_run.history) {
                clearedIDs.insert(c.levelID);
            }
        }

        for (const auto& e : m_rouletteData) {
            if (e.levelID <= 0 || e.levelID == previousID || !inPool(e, glm)) continue;
            if (m_noRepeatPool && clearedIDs.count(e.levelID)) continue;
            pool.push_back(&e);
        }

        // fallback incase every demon in the filter range was already cleared
        if (pool.empty()) {
            for (const auto& e : m_rouletteData) {
                if (e.levelID > 0 && e.levelID != previousID && inPool(e, glm)) {
                    pool.push_back(&e);
                }
            }
        }

        if (pool.empty()) {
            for (const auto& e : m_rouletteData) {
                if (e.levelID > 0 && inPool(e, glm)) {
                    pool.push_back(&e);
                }
            }
        }

        std::string seedSetting = utils::string::trim(Mod::get()->getSettingValue<std::string>("run-seed"));
        if (!seedSetting.empty()) {
            if (m_run.runSeed != seedSetting) {
                m_run.runSeed = seedSetting;
                m_run.rollIndex = 0;
            }

            utils::random::Generator gen(hashSeed(m_run.runSeed, m_run.rollIndex++));
            size_t idx = static_cast<size_t>(gen.generate<uint64_t>(uint64_t{0}, static_cast<uint64_t>(pool.size())));
            m_run.activeTarget = *pool[idx];
        } else {
            m_run.runSeed.clear();
            m_run.rollIndex = 0;
            m_run.activeTarget = *pool[utils::random::generate<size_t>(0, pool.size())];
        }

        if (isSkip) {
            m_run.skipsUsed++;
        }

        m_run.currentPercent = 0;
        m_run.currentAttempts = 0;
        m_run.currentDurationSec = 0;

        saveActiveRun();

        if (onDone) onDone(m_run.activeTarget);
    };

    if (!m_rouletteData.empty() && m_loadedSource == getRunSource()) {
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
    if (getRunMode() == "% At A Time") {
        return std::clamp(m_run.requiredPercent, 1, 100);
    }
    return 100;
}

void RouletteManager::recordAttempt(int levelID) {
    if (!m_run.activeTarget || m_run.activeTarget->levelID != levelID) return;
    m_run.currentAttempts++;
    m_run.totalAttempts++;
}

void RouletteManager::addPlayTime(int levelID, int seconds, bool save) {
    if (!m_run.activeTarget || m_run.activeTarget->levelID != levelID) return;
    m_run.currentDurationSec += seconds;
    m_run.totalDurationSec += seconds;

    if (save) {
        saveActiveRun();
    }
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

    std::string creator = m_run.activeTarget->creator;
    if (creator.empty()) {
        if (auto* saved = GameLevelManager::sharedState()->getSavedLevel(levelID)) {
            creator = saved->m_creatorName;
        }
    }

    m_run.history.push_back(ClearedDemon{
        m_run.activeTarget->name,
        m_run.activeTarget->levelID,
        m_run.activeTarget->position,
        goal,
        m_run.currentAttempts,
        m_run.currentDurationSec,
        creator
    });

    std::string demonName = m_run.activeTarget->name;
    m_run.activeTarget.reset();
    m_run.currentPercent = 0;
    m_run.currentAttempts = 0;
    m_run.currentDurationSec = 0;
    m_run.streak++;
    m_run.bestStreak = std::max(m_run.bestStreak, m_run.streak);

    bool percentMode = Mod::get()->getSettingValue<std::string>("progression-mode") == "% At A Time";
    if (percentMode) {
        int oldGoal = goal;
        if (oldGoal >= 100) {
            m_run.rouletteFinished = true;
            Notification::create(fmt::format("Completed 100% Demon Roulette on {}!", demonName), NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
            archiveCurrentRun();
        } else {
            m_run.requiredPercent = std::min(100, oldGoal + m_percentStep);
            Notification::create(fmt::format("Reached {}%! Next: {}%", oldGoal, m_run.requiredPercent), NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
        }

        } else {
            Notification::create(fmt::format("Cleared {}! Streak: {}", demonName, m_run.streak), NotificationIcon::Success, NOTIFICATION_LONG_TIME)->show();
    }

    saveActiveRun();
}

bool RouletteManager::inPool(const DemonEntry& e, GameLevelManager* glm) const {
    if (!m_includeTwoPlayer && e.twoPlayer) return false;
    if (!m_allLevels && (e.position < m_rangeStart || e.position > m_rangeEnd)) return false;
    if (m_excludeCompleted && glm) {
        if (auto* saved = glm->getSavedLevel(e.levelID); saved && saved->m_normalPercent.value() >= 100) {
            return false;
        }
    }
    return true;
}

void RouletteManager::stopRun() {
    archiveCurrentRun();

    m_run.activeTarget.reset();
    m_run.currentPercent = 0;
    m_run.streak = 0;
    m_run.requiredPercent = m_percentStart;
    m_run.skipsUsed = 0;
    m_run.rouletteFinished = false;
    m_run.runSeed.clear();
    m_run.rollIndex = 0;
    m_leftCard.reset();
    m_rightCard.reset();
    m_run.history.clear();
    m_run.currentAttempts = 0;
    m_run.currentDurationSec = 0;
    m_run.totalAttempts = 0;
    m_run.totalDurationSec = 0;
    m_run.source.clear();
    m_run.mode.clear();

    saveActiveRun();
}

namespace {
    std::string saveSlotKey(int slot) {
        return fmt::format("manual_save_{}", std::clamp(slot, 1, RouletteManager::kSaveSlotCount));
    }

    std::string resolveReadSlotKey(int slot) {
        auto key = saveSlotKey(slot);
        auto* mod = Mod::get();

        if (slot == 1 && !mod->hasSavedValue(key) && mod->hasSavedValue("manual_save")) {
            return "manual_save";
        }

        return key;
    }
}

void RouletteManager::saveManualSnapshot(int slot) {
    Mod::get()->setSavedValue(saveSlotKey(slot), m_run);

    if (slot == 1 && Mod::get()->hasSavedValue("manual_save")) {
        Mod::get()->getSaveContainer().erase("manual_save");
    }
}

bool RouletteManager::hasSavedRun(int slot) const {
    return Mod::get()->hasSavedValue(resolveReadSlotKey(slot));
}

bool RouletteManager::hasAnySavedRun() const {
    for (int i = 1; i <= kSaveSlotCount; ++i) {
        if (hasSavedRun(i)) return true;
    }

    return false;
}

bool RouletteManager::clearSavedSlot(int slot) {
    auto* mod = Mod::get();
    bool removed = false;
    auto key = saveSlotKey(slot);

    if (mod->hasSavedValue(key)) {
        mod->getSaveContainer().erase(key);
        removed = true;
    }

    if (slot == 1 && mod->hasSavedValue("manual_save")) {
        mod->getSaveContainer().erase("manual_save");
        removed = true;
    }

    return removed;
}

std::string RouletteManager::getSaveSlotSummary(int slot) const {
    if (!hasSavedRun(slot)) return "Empty";

    auto run = Mod::get()->getSavedValue<RunState>(resolveReadSlotKey(slot), {});
    std::string src = run.source.empty() ? m_source : run.source;

    if (run.activeTarget) {
        return fmt::format("{} | {} | #{} ({}%)", src, fmt::format("Streak {}", run.streak), run.activeTarget->position, run.currentPercent);
    }

    if (run.rouletteFinished) {
        return fmt::format("{} | Complete | Streak {}", src, run.streak);
    }

    return fmt::format("{} | Streak {}", src, run.streak);
}

bool RouletteManager::loadManualSnapshot(int slot) {
    if (!hasSavedRun(slot)) return false;

    m_run = Mod::get()->getSavedValue<RunState>(resolveReadSlotKey(slot), {});
    m_leftCard.reset();
    m_rightCard.reset();
    saveActiveRun();

    return true;
}

void RouletteManager::restartRun() {
    archiveCurrentRun();

    int keepBest = m_run.bestStreak;
    m_run = RunState{};
    m_run.bestStreak = keepBest;
    m_run.skipsUsed = 0;
    m_run.requiredPercent = m_percentStart;
    m_run.currentAttempts = 0;
    m_run.currentDurationSec = 0;
    m_run.totalAttempts = 0;
    m_run.totalDurationSec = 0;
    m_leftCard.reset();
    m_rightCard.reset();
    saveActiveRun();
}

std::vector<DemonEntry> RouletteManager::buildSpinCards(const DemonEntry& winner) const {
    auto* glm = GameLevelManager::sharedState();
    std::vector<const DemonEntry*> pool;
    for (const auto& e : m_rouletteData) {
        if (e.levelID > 0 && inPool(e, glm)) pool.push_back(&e);
    }

    if (pool.empty()) {
        for (const auto& e : m_rouletteData) pool.push_back(&e);
    }

    std::vector<DemonEntry> cards;
    cards.reserve(34);
    for (int i = 0; i < 34; ++i) {
        if (i == 28 || pool.empty()) {
            cards.push_back(winner);
        } else {
            cards.push_back(*pool[utils::random::generate<size_t>(0, pool.size())]);
        }
    }

    return cards;
}

void RouletteManager::setWheelNeighbors(std::optional<DemonEntry> left, std::optional<DemonEntry> right) {
    m_leftCard = std::move(left);
    m_rightCard = std::move(right);
}

void RouletteManager::archiveCurrentRun() {
    if (m_run.streak == 0 && m_run.history.empty()) return;

    std::tm tmBuf = geode::localtime(std::time(nullptr));
    char buf[32]{};
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmBuf);

    ArchivedRun entry;
    entry.timestamp = buf;
    entry.source = getRunSource();
    entry.mode = getRunMode();
    entry.streak = m_run.streak;
    entry.finished = m_run.rouletteFinished;
    entry.history = m_run.history;
    entry.skipsUsed = m_run.skipsUsed;
    entry.seed = m_run.runSeed;
    entry.totalAttempts = m_run.totalAttempts;
    entry.totalDurationSec = m_run.totalDurationSec;

    auto archive = Mod::get()->getSavedValue<std::vector<ArchivedRun>>("run_archive", {});
    archive.insert(archive.begin(), std::move(entry));
    if (archive.size() > 25) archive.resize(25);
    Mod::get()->setSavedValue("run_archive", archive);
}

std::string RouletteManager::summaryMarkdown() const {
    std::string skipTxt = m_maxSkips > 0
        ? fmt::format("{}/{}", m_run.skipsUsed, m_maxSkips)
        : fmt::format("{}", m_run.skipsUsed);

    std::string seedTxt = m_run.runSeed.empty() ? "Random" : m_run.runSeed;

    std::string md = fmt::format(
        "### Current Run ({} / {})\n"
        "- **Streak:** {} (Best: {})\n"
        "- **Seed:** {} | **Skips Used:** {}\n"
        "- **Attempts:** {} | **Duration:** {}\n\n",

        getRunSource(), getRunMode(), m_run.streak, m_run.bestStreak, seedTxt, skipTxt, m_run.totalAttempts, formatDuration(m_run.totalDurationSec)
    );

    if (m_run.history.empty()) {
        md += "*No demons cleared in this run yet.*\n\n";
    } else {
        md += "**Cleared Demons:**\n";
        for (size_t i = 0; i < m_run.history.size(); ++i) {
            const auto& c = m_run.history[i];
            md += fmt::format("{}. #{} **{}** ({}% | {} atts | {})\n", i + 1, c.position, c.name, c.goalPercent, c.attempts, formatDuration(c.durationSec));
        }
        md += "\n";
    }

    auto archive = Mod::get()->getSavedValue<std::vector<ArchivedRun>>("run_archive", {});
    md += "### Recent Archived Runs\n";
    if (archive.empty()) {
        md += "*No archived runs yet.*";
    } else {
        for (const auto& a : archive) {
            std::string archSeed = a.seed.empty() ? "Random" : a.seed;

            md += fmt::format("- **{}** | {} ({}) | Streak: {} | Skips: {} | Atts: {} | Time: {} | Seed: {}{}\n",
            a.timestamp, a.source, a.mode, a.streak, a.skipsUsed, a.totalAttempts, formatDuration(a.totalDurationSec), archSeed, a.finished ? " [Finished]" : ""
            );

            for (size_t i = 0; i < a.history.size(); ++i) {
                const auto& c = a.history[i];
                md += fmt::format("  {}. #{} {} ({}% | {} atts | {})\n", i + 1, c.position, c.name, c.goalPercent, c.attempts, formatDuration(c.durationSec));
            }
        }
    }

    return md;
}

std::string RouletteManager::summaryText() const {
    std::string seedTxt = m_run.runSeed.empty() ? "Random" : m_run.runSeed;

    std::string txt = fmt::format(
        "Demon Roulette ({} / {}) - Streak: {} (Best: {}) - Skips: {} - Atts: {} - Time: {} - Seed: {}\n",
        getRunSource(), getRunMode(), m_run.streak, m_run.bestStreak, m_run.skipsUsed, m_run.totalAttempts, formatDuration(m_run.totalDurationSec), seedTxt
    );

    for (size_t i = 0; i < m_run.history.size(); ++i) {
        const auto& c = m_run.history[i];
        txt += fmt::format("{}. #{} {} ({}% | {} atts | {})\n", i + 1, c.position, c.name, c.goalPercent, c.attempts, formatDuration(c.durationSec));
    }

    return txt;
}