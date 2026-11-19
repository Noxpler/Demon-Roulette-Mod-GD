#include "RouletteManager.hpp"
#include "DemonApi.hpp"
#include "LevelOpener.hpp"

#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/utils/string.hpp>
#include <matjson.hpp>

#include <algorithm>
#include <climits>
#include <random>

using namespace geode::prelude;

RouletteManager* RouletteManager::get() {
    static RouletteManager instance;
    return &instance;
}

RouletteManager::RouletteManager() {
    syncSettings();
    m_run = run_save::loadState(getSourceName());
    m_archive = run_save::loadArchive();

    std::string selfID = Mod::get()->getID();
    m_settingsListener = SettingChangedEventV3().listen(
        [this, selfID](std::string_view modID, std::string_view, std::shared_ptr<SettingV3>) {
            if (modID == selfID) {
                syncSettings();
            }
        }
    );
}

RouletteManager::~RouletteManager() {
    run_save::saveState(m_run);
}

void RouletteManager::syncSettings() {
    auto* mod = Mod::get();
    DemonSource newSource = (mod->getSettingValue<std::string>("source") == "Pointercrate")
        ? DemonSource::Pointercrate
        : DemonSource::AREDL;

    if (m_source != newSource) {
        m_source = newSource;
        m_entries.clear();
        m_loadedSource.reset();
    }

    m_progressionMode = (mod->getSettingValue<std::string>("progression-mode") == "% At A Time")
        ? ProgressionMode::IncrementalPercent
        : ProgressionMode::Completion;

    std::string newSeed = utils::string::trim(mod->getSettingValue<std::string>("run-seed"));
    if (newSeed != m_settingSeed) {
        m_settingSeed = newSeed;
        if (!m_settingSeed.empty()) {
            m_run.runSeedText = m_settingSeed;
            m_run.runSeedHash = run_save::hashSeed(m_run.runSeedText);
            if (!m_run.activeTarget.has_value() && m_run.streak == 0) {
                m_run.rollIndex = 0;
            }
        } else if (!m_run.activeTarget.has_value() && m_run.streak == 0) {
            m_run.runSeedText.clear();
            m_run.runSeedHash = 0;
            m_run.rollIndex = 0;
        }
    }

    m_includeTwoPlayer = mod->getSettingValue<bool>("include-two-player");
    m_excludeCompleted = mod->getSettingValue<bool>("exclude-completed");
    m_strictMode = mod->getSettingValue<bool>("strict-mode");
    m_wheelSfx = mod->getSettingValue<bool>("wheel-sfx");
    m_inLevelHud = mod->getSettingValue<bool>("in-level-hud");
    m_hudCorner = mod->getSettingValue<std::string>("hud-corner");
    m_hudScale = std::clamp(static_cast<float>(mod->getSettingValue<double>("hud-scale")), 0.2f, 0.8f);
    m_autoNavigate = mod->getSettingValue<bool>("auto-navigate");

    bool customRange = mod->getSettingValue<bool>("use-custom-range");
    m_rankPreset = mod->getSettingValue<std::string>("rank-preset");
    if (customRange) {
        m_rankPreset = "Custom";
        m_allLevels = false;
        m_rangeStart = std::max(1, static_cast<int>(mod->getSettingValue<int64_t>("range-start")));
        m_rangeEnd = std::max(m_rangeStart, static_cast<int>(mod->getSettingValue<int64_t>("range-end")));
    } else if (m_rankPreset == "Main List (#1-75)") {
        m_allLevels = false;
        m_rangeStart = 1;
        m_rangeEnd = 75;
    } else if (m_rankPreset == "Extended List (#76-150)") {
        m_allLevels = false;
        m_rangeStart = 76;
        m_rangeEnd = 150;
    } else if (m_rankPreset == "Top 150 (#1-150)") {
        m_allLevels = false;
        m_rangeStart = 1;
        m_rangeEnd = 150;
    } else if (m_rankPreset == "Legacy (#151+)") {
        m_allLevels = false;
        m_rangeStart = 151;
        m_rangeEnd = 999999;
    } else {
        m_allLevels = true;
        m_rangeStart = 1;
        m_rangeEnd = 999999;
    }
}

std::string RouletteManager::getRangeSummary() const {
    if (m_rankPreset == "Main List (#1-75)") return "Main";
    if (m_rankPreset == "Extended List (#76-150)") return "Extended";
    if (m_rankPreset == "Top 150 (#1-150)") return "Top 150";
    if (m_rankPreset == "Legacy (#151+)") return "#151+";
    if (m_allLevels) return "All";
    return fmt::format("#{}-#{}", m_rangeStart, m_rangeEnd);
}

std::string RouletteManager::getSourceName() const {
    return m_source == DemonSource::AREDL ? "AREDL" : "Pointercrate";
}

std::string RouletteManager::getModeName() const {
    return m_progressionMode == ProgressionMode::IncrementalPercent ? "% At A Time" : "Completion";
}

int RouletteManager::getGoalPercent() const {
    return m_progressionMode == ProgressionMode::IncrementalPercent
        ? std::clamp(m_run.requiredPercent, 1, 100)
        : 100;
}

void RouletteManager::initSeed() {
    if (!m_settingSeed.empty()) {
        m_run.runSeedText = m_settingSeed;
        m_run.runSeedHash = run_save::hashSeed(m_run.runSeedText);
        return;
    }
    if (m_run.runSeedText.empty() || m_run.runSeedHash == 0) {
        m_run.runSeedText = run_save::makeSeed();
        m_run.runSeedHash = run_save::hashSeed(m_run.runSeedText);
    }
}

void RouletteManager::refreshList(std::function<void(bool ok)> onDone) {
    if (m_fetching) {
        if (onDone) onDone(false);
        return;
    }
    m_entries.clear();
    m_loadedSource.reset();
    loadList(m_source, true, std::move(onDone));
}

void RouletteManager::resetRunFields() {
    m_run.activeTarget.reset();
    m_run.stopped = false;
    m_run.rouletteFinished = false;
    m_run.currentRunArchived = false;
    m_run.streak = 0;
    m_run.skipsUsed = 0;
    m_run.currentPercent = 0;
    m_run.requiredPercent = 1;
    m_run.rollIndex = 0;
    m_run.runSeedText.clear();
    m_run.runSeedHash = 0;
    m_run.history.clear();
}

void RouletteManager::spin(std::function<void(std::optional<DemonEntry>)> onSettled, bool forceRefresh) {
    if (m_fetching || m_spinning) return;
    syncSettings();
    m_spinning = true;

    bool reroll = hasActiveTarget() && !m_run.rouletteFinished;
    loadList(m_source, forceRefresh, [this, reroll, onSettled = std::move(onSettled)](bool) {
        if (m_run.rouletteFinished) {
            resetRunFields();
        }
        initSeed();

        auto chosen = pickRandom();
        if (chosen.has_value()) {
            m_run.rollIndex++;
            if (reroll) {
                m_run.skipsUsed++;
            }
            m_run.currentRunArchived = false;
            m_run.activeTarget = chosen;
            m_run.stopped = false;
            m_run.currentPercent = 0;
            run_save::saveState(m_run);
        }

        m_spinning = false;
        if (onSettled) onSettled(chosen);
    });
}

bool RouletteManager::inPool(const DemonEntry& entry, GameLevelManager* glm) const {
    if (entry.levelID <= 0) return false;
    if (!m_includeTwoPlayer && entry.twoPlayer) return false;
    if (!m_allLevels && entry.position > 0 && (entry.position < m_rangeStart || entry.position > m_rangeEnd)) {
        return false;
    }
    if (glm) {
        if (auto* saved = glm->getSavedLevel(entry.levelID); saved && saved->m_normalPercent.value() >= 100) {
            return false;
        }
    }
    return true;
}

std::vector<DemonEntry> RouletteManager::makeReel(const DemonEntry& chosen, size_t count) const {
    auto* glm = m_excludeCompleted ? GameLevelManager::sharedState() : nullptr;
    std::vector<const DemonEntry*> pool;
    pool.reserve(m_entries.size());
    for (const auto& entry : m_entries) {
        if (inPool(entry, glm)) {
            pool.push_back(&entry);
        }
    }

    static std::mt19937 rng(std::random_device{}());
    std::vector<DemonEntry> reel;
    reel.reserve(count);
    if (pool.empty()) {
        reel.assign(count, chosen);
        return reel;
    }

    std::uniform_int_distribution<size_t> dist(0, pool.size() - 1);
    for (size_t i = 0; i < count; ++i) {
        reel.push_back(*pool[dist(rng)]);
    }
    return reel;
}

std::optional<DemonEntry> RouletteManager::pickRandom() const {
    auto* glm = m_excludeCompleted ? GameLevelManager::sharedState() : nullptr;
    int playID = 0;
    if (auto* pl = PlayLayer::get(); pl && pl->m_level) {
        playID = static_cast<int>(pl->m_level->m_levelID.value());
    }
    int prevID = m_run.activeTarget ? m_run.activeTarget->levelID : 0;

    std::vector<const DemonEntry*> fresh;
    std::vector<const DemonEntry*> all;
    all.reserve(m_entries.size());

    for (const auto& entry : m_entries) {
        if (!inPool(entry, glm)) continue;
        all.push_back(&entry);
        if (entry.levelID != prevID && entry.levelID != playID) {
            fresh.push_back(&entry);
        }
    }

    const auto& pool = !fresh.empty() ? fresh : all;
    if (pool.empty()) return std::nullopt;

    uint64_t rolled = run_save::mix64(m_run.runSeedHash ^ (m_run.rollIndex * 0x9e3779b97f4a7c15ULL));
    return *pool[static_cast<size_t>(rolled % pool.size())];
}

void RouletteManager::loadList(DemonSource src, bool forceRefresh, std::function<void(bool ok)> onDone) {
    if (!forceRefresh && m_loadedSource == src && !m_entries.empty()) {
        if (onDone) onDone(true);
        return;
    }
    fetchList(src, forceRefresh, std::move(onDone));
}

void RouletteManager::fetchList(DemonSource src, bool forceRefresh, std::function<void(bool ok)> onDone) {
    bool pc = (src == DemonSource::Pointercrate);
    std::string cacheKey = pc ? "pointercrate_v2_cache.json" : "aredl_v2_cache.json";

    auto onListLoaded = [this, src, pc, onDone = std::move(onDone)](std::optional<std::string> jsonStr) {
        m_fetching = false;
        if (!jsonStr) {
            if (onDone) onDone(false);
            return;
        }
        auto parsed = matjson::parse(*jsonStr).ok();
        if (!parsed) {
            if (onDone) onDone(false);
            return;
        }
        auto arrRes = parsed->asArray();
        if (!arrRes.isOk()) {
            if (onDone) onDone(false);
            return;
        }

        m_entries.clear();
        m_entries.reserve((*arrRes).size());
        for (const auto& item : *arrRes) {
            DemonEntry entry;
            entry.name = item["name"].asString().unwrapOr("Unknown");
            entry.position = item["position"].as<int>().unwrapOr(0);
            entry.levelID = item["level_id"].as<int>().unwrapOr(0);
            entry.source = pc ? "Pointercrate" : "AREDL";
            entry.twoPlayer = item["two_player"].asBool().unwrapOr(false);
            if (entry.levelID > 0) {
                m_entries.push_back(std::move(entry));
            }
        }

        std::sort(m_entries.begin(), m_entries.end(), [](const DemonEntry& a, const DemonEntry& b) {
            int posA = a.position > 0 ? a.position : INT_MAX;
            int posB = b.position > 0 ? b.position : INT_MAX;
            return posA != posB ? posA < posB : a.levelID < b.levelID;
        });

        m_loadedSource = src;
        if (onDone) onDone(!m_entries.empty());
    };

    m_fetching = true;
    if (pc) {
        DemonApi::get()->fetchPaged(
            "https://pointercrate.com/api/v2/demons/listed/",
            100, 15, cacheKey, forceRefresh, std::move(onListLoaded)
        );
    } else {
        DemonApi::get()->fetch(
            "https://api.aredl.net/v2/api/aredl/levels",
            cacheKey, forceRefresh, std::move(onListLoaded)
        );
    }
}

void RouletteManager::openTargetLevel(std::function<void(bool ok)> onDone) {
    if (!hasActiveTarget()) {
        if (onDone) onDone(false);
        return;
    }
    LevelOpener::get()->open(m_run.activeTarget->levelID, std::move(onDone));
}

void RouletteManager::completeTarget() {
    if (!hasActiveTarget()) return;

    int goalPct = getGoalPercent();
    m_run.streak++;
    m_run.bestStreak = std::max(m_run.bestStreak, m_run.streak);
    m_run.currentPercent = std::max(m_run.currentPercent, goalPct);

    m_run.history.push_back(fmt::format(
        "{} (#{}) - {}% (Streak {})",
        m_run.activeTarget->name, m_run.activeTarget->position, goalPct, m_run.streak
    ));

    if (m_progressionMode == ProgressionMode::IncrementalPercent) {
        if (m_run.requiredPercent < 100) {
            m_run.requiredPercent++;
            m_run.rouletteFinished = false;
        } else {
            m_run.requiredPercent = 100;
            m_run.rouletteFinished = true;
        }
    }

    m_run.activeTarget.reset();
    m_run.stopped = false;
    if (m_run.rouletteFinished) {
        archiveRun("100% Complete");
    }
    saveRun();
}

bool RouletteManager::updatePercent(int percent, bool saveNow) {
    if (!hasActiveTarget()) return false;
    int clamped = std::clamp(percent, 0, 100);
    bool improved = clamped > m_run.currentPercent;
    if (improved) {
        m_run.currentPercent = clamped;
        if (m_progressionMode == ProgressionMode::IncrementalPercent) {
            int goal = getGoalPercent();
            if (goal < 100 && clamped >= goal) {
                completeTarget();
                return true;
            }
        }
    }
    if (saveNow && (improved || clamped > 0)) {
        saveRun();
    }
    return false;
}

void RouletteManager::flushSave() {
    if (hasActiveTarget() && m_run.currentPercent > 0) {
        saveRun();
    }
}

void RouletteManager::stopRun() {
    if (hasActiveTarget() || m_run.streak > 0) {
        saveRun();
    }
    if (m_run.streak > 0 || !m_run.history.empty()) {
        archiveRun("Stopped");
    }
    m_run.activeTarget.reset();
    m_run.stopped = true;
    m_run.currentPercent = 0;
    run_save::saveState(m_run);
}

void RouletteManager::restartRun() {
    if (!m_run.rouletteFinished && (m_run.streak > 0 || !m_run.history.empty())) {
        archiveRun("Restarted");
    }
    resetRunFields();
    initSeed();
    run_save::saveState(m_run);
}

void RouletteManager::archiveRun(const std::string& outcome) {
    if (m_run.currentRunArchived || (m_run.streak <= 0 && m_run.history.empty())) {
        return;
    }

    ArchivedRun entry;
    entry.timestamp = run_save::nowString();
    entry.outcome = outcome;
    entry.source = getSourceName();
    entry.mode = getModeName();
    entry.range = getRangeSummary();
    entry.seed = m_run.runSeedText;
    entry.streak = m_run.streak;
    entry.skipsUsed = m_run.skipsUsed;
    entry.goalPercent = getGoalPercent();
    entry.cleared = m_run.history;

    m_archive.insert(m_archive.begin(), std::move(entry));
    if (m_archive.size() > 25) {
        m_archive.resize(25);
    }
    m_run.currentRunArchived = true;
    run_save::saveArchive(m_archive);
}

bool RouletteManager::saveRun() {
    return run_save::saveSlot(m_run, getModeName(), getSourceName());
}

bool RouletteManager::loadSavedRun() {
    std::string savedMode;
    std::string savedSrc;
    auto loaded = run_save::loadSlot(m_run.bestStreak, savedMode, savedSrc);
    if (!loaded) return false;

    m_run = std::move(*loaded);
    if (savedMode == "Completion" || savedMode == "% At A Time") {
        Mod::get()->setSettingValue("progression-mode", savedMode);
    }
    if (savedSrc == "AREDL" || savedSrc == "Pointercrate") {
        Mod::get()->setSettingValue("source", savedSrc);
    }
    syncSettings();
    run_save::saveState(m_run);
    return true;
}

bool RouletteManager::hasSavedRun() const {
    return run_save::hasSlot();
}

void RouletteManager::setNeighbors(int targetID, const DemonEntry& left, const DemonEntry& right) {
    m_spinID = targetID;
    m_spinLeft = left;
    m_spinRight = right;
}

bool RouletteManager::getNeighbors(int targetID, DemonEntry& outLeft, DemonEntry& outRight) const {
    if (m_spinID <= 0 || m_spinID != targetID) return false;
    outLeft = m_spinLeft;
    outRight = m_spinRight;
    return true;
}

std::string RouletteManager::summaryMarkdown() const {
    return run_save::summaryMarkdown(
        m_run, m_archive, getSourceName(), getRangeSummary(), getModeName(), getGoalPercent()
    );
}

std::string RouletteManager::summaryText() const {
    return run_save::summaryText(
        m_run, getSourceName(), getRangeSummary(), getModeName(), getGoalPercent()
    );
}
