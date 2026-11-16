#include "RouletteManager.hpp"
#include "ApiService.hpp"

#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/GJSearchObject.hpp>
#include <Geode/binding/LevelBrowserLayer.hpp>
#include <Geode/binding/LevelInfoLayer.hpp>
#include <Geode/binding/LevelManagerDelegate.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/ui/Notification.hpp>
#include <matjson.hpp>

#include <algorithm>
#include <chrono>
#include <climits>
#include <ctime>
#include <random>
#include <unordered_set>

using namespace cocos2d;
using namespace geode::prelude;

namespace {

std::string trimSeed(std::string_view s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string_view::npos) return {};
    size_t end = s.find_last_not_of(" \t\r\n");
    return std::string(s.substr(start, end - start + 1));
}

uint64_t hashSeedFnv1a(std::string_view text) {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : text) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    return hash == 0 ? 1ULL : hash;
}

uint64_t splitmix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

std::string formatLocalTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &t);
#else
    localtime_r(&t, &tmBuf);
#endif
    char buf[32]{};
    if (std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmBuf) > 0) {
        return std::string(buf);
    }
    return "Unknown";
}

matjson::Value archivedRunToJson(const ArchivedRun& r) {
    std::vector<matjson::Value> clearedJson;
    for (const auto& c : r.cleared) {
        clearedJson.emplace_back(c);
    }
    return matjson::makeObject({
        {"timestamp", r.timestamp},
        {"outcome", r.outcome},
        {"source", r.source},
        {"mode", r.mode},
        {"range", r.range},
        {"seed", r.seed},
        {"streak", r.streak},
        {"skips_used", r.skipsUsed},
        {"goal_percent", r.goalPercent},
        {"cleared", matjson::Value(std::move(clearedJson))}
    });
}

std::optional<ArchivedRun> archivedRunFromJson(const matjson::Value& v) {
    if (!v.isObject()) return std::nullopt;
    ArchivedRun r;
    r.timestamp = v["timestamp"].asString().unwrapOr("Unknown");
    r.outcome = v["outcome"].asString().unwrapOr("Stopped");
    r.source = v["source"].asString().unwrapOr("AREDL");
    r.mode = v["mode"].asString().unwrapOr("Completion");
    r.range = v["range"].asString().unwrapOr("All");
    r.seed = v["seed"].asString().unwrapOr("");
    r.streak = std::max(0, static_cast<int>(v["streak"].asInt().unwrapOr(0)));
    r.skipsUsed = std::max(0, static_cast<int>(v["skips_used"].asInt().unwrapOr(0)));
    r.goalPercent = std::clamp(static_cast<int>(v["goal_percent"].asInt().unwrapOr(100)), 1, 100);
    if (auto arr = v["cleared"].asArray()) {
        for (const auto& item : arr.unwrap()) {
            if (auto s = item.asString()) {
                r.cleared.push_back(s.unwrap());
            }
        }
    }
    return r;
}

matjson::Value entryToJson(const DemonEntry& e) {
    return matjson::makeObject({
        {"name", e.name},
        {"level_id", e.levelID},
        {"position", e.position},
        {"two_player", e.twoPlayer},
        {"difficulty", e.difficulty},
        {"source", e.source}
    });
}

std::optional<DemonEntry> entryFromJson(const matjson::Value& v) {
    if (!v.isObject()) return std::nullopt;
    int levelID = static_cast<int>(v["level_id"].asInt().unwrapOr(0));
    if (levelID <= 0) return std::nullopt;

    DemonEntry e;
    e.name = v["name"].asString().unwrapOr("Unknown");
    e.levelID = levelID;
    e.position = static_cast<int>(v["position"].asInt().unwrapOr(0));
    e.twoPlayer = v["two_player"].asBool().unwrapOr(false);
    e.difficulty = v["difficulty"].asString().unwrapOr("Extreme Demon");
    e.source = v["source"].asString().unwrapOr("AREDL");
    return e;
}

std::string formatAredlStatus(std::string_view status) {
    if (status == "MainList") return "Extreme Demon (Main)";
    if (status == "ExtendedList") return "Extreme Demon (Extended)";
    if (status == "Legacy") return "Extreme Demon (Legacy)";
    return "Extreme Demon";
}

class LevelNavigator final : public LevelManagerDelegate {
public:
    static LevelNavigator* get() {
        static LevelNavigator instance;
        return &instance;
    }

    void openLevel(int levelID, std::function<void(bool)> onComplete) {
        if (levelID <= 0) {
            if (onComplete) onComplete(false);
            return;
        }

        m_pendingLevelID = levelID;
        m_onComplete = std::move(onComplete);

        auto* glm = GameLevelManager::sharedState();
        if (!glm) {
            completeCallback(false);
            return;
        }

        std::string query = std::to_string(levelID);
        auto* searchObj = GJSearchObject::create(SearchType::Search, query);
        if (!searchObj) {
            completeCallback(false);
            return;
        }

        if (auto* stored = glm->getStoredOnlineLevels(searchObj->getKey())) {
            if (auto* match = findMatchingLevel(stored, levelID)) {
                pushLevelSceneWhenReady(match);
                return;
            }
        }

        m_pendingKey = searchObj->getKey() ? std::string(searchObj->getKey()) : "";
        glm->m_levelManagerDelegate = this;
        glm->getOnlineLevels(searchObj);
    }

    void loadLevelsFinished(CCArray* levels, char const* key) override {
        handleLevelsLoaded(levels, key);
    }

    void loadLevelsFinished(CCArray* levels, char const* key, int type) override {
        handleLevelsLoaded(levels, key);
    }

    void loadLevelsFailed(char const* key) override {
        handleLevelsFailed(key);
    }

    void loadLevelsFailed(char const* key, int type) override {
        handleLevelsFailed(key);
    }

    void setupPageInfo(gd::string info, char const* key) override {}

private:
    LevelNavigator() = default;

    int m_pendingLevelID = 0;
    std::string m_pendingKey;
    std::function<void(bool)> m_onComplete;

    void completeCallback(bool ok) {
        if (m_onComplete) {
            auto cb = std::move(m_onComplete);
            m_onComplete = nullptr;
            cb(ok);
        }
    }

    static GJGameLevel* findMatchingLevel(CCArray* levels, int targetID) {
        if (!levels || levels->count() == 0) return nullptr;
        for (unsigned int i = 0; i < levels->count(); ++i) {
            if (auto* lvl = typeinfo_cast<GJGameLevel*>(levels->objectAtIndex(i))) {
                if (static_cast<int>(lvl->m_levelID.value()) == targetID) {
                    return lvl;
                }
            }
        }
        return nullptr;
    }

    void handleLevelsLoaded(CCArray* levels, char const* key) {
        if (m_pendingLevelID == 0) return;
        if (!m_pendingKey.empty() && key && m_pendingKey != key) return;

        auto* glm = GameLevelManager::sharedState();
        if (glm && glm->m_levelManagerDelegate == this) {
            glm->m_levelManagerDelegate = nullptr;
        }

        int targetID = m_pendingLevelID;
        m_pendingLevelID = 0;
        m_pendingKey.clear();

        GJGameLevel* level = findMatchingLevel(levels, targetID);
        if (!level && glm) {
            level = glm->getSavedLevel(targetID);
        }

        if (level) {
            pushLevelSceneWhenReady(level);
        } else {
            openSearchFallback(targetID);
        }
    }

    void handleLevelsFailed(char const* key) {
        if (m_pendingLevelID == 0) return;
        if (!m_pendingKey.empty() && key && m_pendingKey != key) return;

        auto* glm = GameLevelManager::sharedState();
        if (glm && glm->m_levelManagerDelegate == this) {
            glm->m_levelManagerDelegate = nullptr;
        }

        int targetID = m_pendingLevelID;
        m_pendingLevelID = 0;
        m_pendingKey.clear();

        if (glm) {
            if (auto* saved = glm->getSavedLevel(targetID)) {
                pushLevelSceneWhenReady(saved);
                return;
            }
        }

        Notification::create("Could not download level from GD servers.", NotificationIcon::Error)->show();
        completeCallback(false);
    }

    void openSearchFallback(int levelID) {
        auto* searchObj = GJSearchObject::create(SearchType::Search, std::to_string(levelID));
        if (!searchObj) {
            completeCallback(false);
            return;
        }
        Ref<GJSearchObject> searchRef = searchObj;
        if (auto* pl = PlayLayer::get()) {
            pl->onQuit();
        }
        auto startTime = std::chrono::steady_clock::now();
        waitOutTransitionAndPush([searchRef]() -> bool {
            return presentLevelScene(LevelBrowserLayer::scene(searchRef.data()));
        }, startTime);
        completeCallback(true);
    }

    void pushLevelSceneWhenReady(GJGameLevel* level) {
        if (!level) {
            completeCallback(false);
            return;
        }

        Ref<GJGameLevel> levelRef = level;
        if (auto* pl = PlayLayer::get()) {
            pl->onQuit();
        }

        auto startTime = std::chrono::steady_clock::now();
        waitOutTransitionAndPush([levelRef]() -> bool {
            return presentLevelScene(LevelInfoLayer::scene(levelRef.data(), false));
        }, startTime);
        completeCallback(true);
    }

    static bool presentLevelScene(CCScene* scene) {
        if (!scene) return true;
        auto* director = CCDirector::get();
        auto* running = director->getRunningScene();
        bool onLevelScreen = running && (
            running->getChildByType<LevelInfoLayer>(0) != nullptr ||
            running->getChildByType<LevelBrowserLayer>(0) != nullptr
        );
        auto* transition = CCTransitionFade::create(0.4f, scene);
        return onLevelScreen
            ? director->replaceScene(transition)
            : director->pushScene(transition);
    }

    static void waitOutTransitionAndPush(
        std::function<bool()> action,
        std::chrono::steady_clock::time_point startTime
    ) {
        auto* director = CCDirector::get();
        auto* running = director ? director->getRunningScene() : nullptr;
        bool busy = (PlayLayer::get() != nullptr) ||
                    (director && director->m_pNextScene != nullptr) ||
                    (running && typeinfo_cast<CCTransitionScene*>(running) != nullptr);

        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - startTime
        ).count();

        if (!busy) {
            if (action()) {
                return;
            }
        }

        if (elapsed >= 3000) {
            action();
            return;
        }

        geode::queueInMainThread([action = std::move(action), startTime]() mutable {
            waitOutTransitionAndPush(std::move(action), startTime);
        });
    }
};

} // namespace

RouletteManager* RouletteManager::s_instance = nullptr;

RouletteManager* RouletteManager::get() {
    if (!s_instance) {
        s_instance = new RouletteManager();
    }
    return s_instance;
}

RouletteManager::RouletteManager() {
    syncSettings();
    loadActiveState();
    loadArchive();

    listenForAllSettingChanges([this](std::string_view, std::shared_ptr<SettingV3>) {
        this->syncSettings();
    });
}

RouletteManager::~RouletteManager() {
    saveActiveState();
}

void RouletteManager::syncSettings() {
    auto* mod = Mod::get();
    std::string srcStr = mod->getSettingValue<std::string>("source");
    DemonSource newSource = (srcStr == "Pointercrate") ? DemonSource::Pointercrate : DemonSource::AREDL;

    if (m_source != newSource) {
        m_source = newSource;
        m_entries.clear();
        m_loadedEntriesSource.reset();
    }

    std::string modeStr = mod->getSettingValue<std::string>("progression-mode");
    m_progressionMode = (modeStr == "% At A Time")
        ? ProgressionMode::IncrementalPercent
        : ProgressionMode::Completion;

    std::string newConfiguredSeed = trimSeed(mod->getSettingValue<std::string>("run-seed"));
    if (newConfiguredSeed != m_configuredSeed) {
        m_configuredSeed = newConfiguredSeed;
        if (!m_configuredSeed.empty()) {
            m_runSeedText = m_configuredSeed;
            m_runSeedHash = hashSeedFnv1a(m_runSeedText);
            if (!m_runActive && m_streak == 0) {
                m_rollIndex = 0;
            }
        } else if (!m_runActive && m_streak == 0) {
            m_runSeedText.clear();
            m_runSeedHash = 0;
            m_rollIndex = 0;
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

    bool useCustomRange = mod->getSettingValue<bool>("use-custom-range");
    m_rankPreset = mod->getSettingValue<std::string>("rank-preset");
    if (useCustomRange) {
        m_rankPreset = "Custom";
        m_allLevels = false;
        int start = static_cast<int>(mod->getSettingValue<int64_t>("range-start"));
        int end = static_cast<int>(mod->getSettingValue<int64_t>("range-end"));
        m_rangeStart = std::max(1, start);
        m_rangeEnd = std::max(m_rangeStart, end);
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

    notifyListeners();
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

std::string RouletteManager::getProgressionModeName() const {
    return m_progressionMode == ProgressionMode::IncrementalPercent ? "% At A Time" : "Completion";
}

int RouletteManager::getRequiredPercent() const {
    return std::clamp(m_requiredPercent, 1, 100);
}

int RouletteManager::getGoalPercent() const {
    return m_progressionMode == ProgressionMode::IncrementalPercent ? getRequiredPercent() : 100;
}

int RouletteManager::addStateListener(std::function<void()> cb) {
    int token = m_nextListenerToken++;
    m_listeners.emplace_back(token, std::move(cb));
    return token;
}

void RouletteManager::removeStateListener(int token) {
    m_listeners.erase(
        std::remove_if(m_listeners.begin(), m_listeners.end(), [token](const auto& pair) {
            return pair.first == token;
        }),
        m_listeners.end()
    );
}

void RouletteManager::notifyListeners() {
    auto copy = m_listeners;
    for (const auto& [_, cb] : copy) {
        if (cb) cb();
    }
}

std::string RouletteManager::cachePath(DemonSource src) const {
    return src == DemonSource::Pointercrate ? "pointercrate_v2_cache.json" : "aredl_v2_cache.json";
}

void RouletteManager::refreshList(std::function<void(bool ok)> onDone) {
    if (m_fetching) {
        if (onDone) onDone(false);
        return;
    }
    m_entries.clear();
    m_loadedEntriesSource.reset();
    loadList(m_source, true, [this, onDone = std::move(onDone)](bool ok) {
        notifyListeners();
        if (onDone) onDone(ok);
    });
}

void RouletteManager::ensureRunSeed() {
    if (!m_configuredSeed.empty()) {
        m_runSeedText = m_configuredSeed;
        m_runSeedHash = hashSeedFnv1a(m_runSeedText);
        return;
    }
    if (m_runSeedText.empty() || m_runSeedHash == 0) {
        std::random_device rd;
        uint32_t raw = static_cast<uint32_t>(rd());
        if (raw == 0) raw = 0x5A17C0DEu;
        m_runSeedText = fmt::format("{:08X}", raw);
        m_runSeedHash = hashSeedFnv1a(m_runSeedText);
    }
}

void RouletteManager::spin(std::function<void(std::optional<DemonEntry>)> onSettled, bool forceRefresh) {
    if (m_state != RouletteState::Idle && m_state != RouletteState::Settled) return;
    syncSettings();
    m_state = RouletteState::Fetching;

    bool wasReroll = hasActiveTarget() && !m_rouletteFinished;
    loadList(m_source, forceRefresh, [this, wasReroll, onSettled = std::move(onSettled)](bool) {
        m_state = RouletteState::Spinning;
        if (m_rouletteFinished) {
            m_rouletteFinished = false;
            m_currentRunArchived = false;
            m_requiredPercent = 1;
            m_streak = 0;
            m_skipsUsed = 0;
            m_rollIndex = 0;
            m_runSeedText.clear();
            m_runSeedHash = 0;
            m_history.clear();
        }
        ensureRunSeed();
        auto chosen = pickRandom();
        if (chosen.has_value()) {
            m_rollIndex++;
            if (wasReroll) {
                m_skipsUsed++;
            }
            m_currentRunArchived = false;
            m_activeTarget = chosen;
            m_runActive = true;
            m_stopped = false;
            m_currentPercent = 0;
            saveActiveState();
        }
        m_state = RouletteState::Settled;
        notifyListeners();
        if (onSettled) onSettled(chosen);
        m_state = RouletteState::Idle;
    });
}

std::vector<DemonEntry> RouletteManager::getFilteredEntries() const {
    auto* glm = m_excludeCompleted ? GameLevelManager::sharedState() : nullptr;
    std::vector<DemonEntry> candidates;
    for (const auto& entry : m_entries) {
        if (entry.levelID <= 0) continue;
        if (!m_includeTwoPlayer && entry.twoPlayer) continue;
        if (!m_allLevels && entry.position > 0) {
            if (entry.position < m_rangeStart || entry.position > m_rangeEnd) {
                continue;
            }
        }
        if (glm) {
            if (auto* saved = glm->getSavedLevel(entry.levelID); saved && saved->m_normalPercent.value() >= 100) {
                continue;
            }
        }
        candidates.push_back(entry);
    }
    return candidates;
}

std::optional<DemonEntry> RouletteManager::pickRandom() const {
    auto candidates = getFilteredEntries();
    if (candidates.empty()) return std::nullopt;

    std::sort(candidates.begin(), candidates.end(), [](const DemonEntry& a, const DemonEntry& b) {
        int posA = a.position > 0 ? a.position : INT_MAX;
        int posB = b.position > 0 ? b.position : INT_MAX;
        if (posA != posB) return posA < posB;
        return a.levelID < b.levelID;
    });

    int currentPlayID = 0;
    if (auto* pl = PlayLayer::get(); pl && pl->m_level) {
        currentPlayID = static_cast<int>(pl->m_level->m_levelID.value());
    }
    int prevTargetID = m_activeTarget ? m_activeTarget->levelID : 0;

    if ((prevTargetID > 0 || currentPlayID > 0) && candidates.size() > 1) {
        std::vector<DemonEntry> unplayed;
        for (const auto& c : candidates) {
            if (c.levelID != prevTargetID && c.levelID != currentPlayID) {
                unplayed.push_back(c);
            }
        }
        if (!unplayed.empty()) {
            candidates = std::move(unplayed);
        }
    }

    uint64_t rolled = splitmix64(m_runSeedHash ^ (m_rollIndex * 0x9e3779b97f4a7c15ULL));
    return candidates[static_cast<size_t>(rolled % candidates.size())];
}

void RouletteManager::loadList(DemonSource src, bool forceRefresh, std::function<void(bool ok)> onDone) {
    if (!forceRefresh && m_loadedEntriesSource == src && !m_entries.empty()) {
        if (onDone) onDone(true);
        return;
    }

    if (src == DemonSource::Pointercrate) {
        fetchPointercrate(forceRefresh, std::move(onDone));
    } else {
        fetchAredl(forceRefresh, std::move(onDone));
    }
}

void RouletteManager::fetchPointercrate(bool forceRefresh, std::function<void(bool ok)> onDone) {
    std::string url = "https://pointercrate.com/api/v2/demons/listed/";
    ApiService::Options opts;
    opts.cacheKey = cachePath(DemonSource::Pointercrate);
    opts.forceRefresh = forceRefresh;

    m_fetching = true;
    ApiService::get()->fetchPagedArray(url, 100, 15, opts, [this, onDone = std::move(onDone)](std::optional<std::string> jsonStr) {
        m_fetching = false;
        if (!jsonStr) {
            if (onDone) onDone(false);
            return;
        }

        auto res = matjson::parse(*jsonStr);
        if (!res.isOk()) {
            if (onDone) onDone(false);
            return;
        }

        auto val = res.unwrap();
        auto arrRes = val.asArray();
        if (!arrRes.isOk()) {
            if (onDone) onDone(false);
            return;
        }

        m_entries.clear();
        for (const auto& item : arrRes.unwrap()) {
            DemonEntry entry;
            entry.name = item["name"].asString().unwrapOr("Unknown");
            entry.position = static_cast<int>(item["position"].asInt().unwrapOr(0));
            entry.levelID = static_cast<int>(item["level_id"].asInt().unwrapOr(0));
            entry.source = "Pointercrate";
            if (entry.position > 0 && entry.position <= 75) {
                entry.difficulty = "Extreme Demon (Main)";
            } else if (entry.position > 75 && entry.position <= 150) {
                entry.difficulty = "Extreme Demon (Extended)";
            } else {
                entry.difficulty = "Extreme Demon (Legacy)";
            }
            if (item.contains("two_player")) {
                entry.twoPlayer = item["two_player"].asBool().unwrapOr(false);
            }
            if (entry.levelID > 0) {
                m_entries.push_back(std::move(entry));
            }
        }

        m_loadedEntriesSource = DemonSource::Pointercrate;
        if (onDone) onDone(!m_entries.empty());
    });
}

void RouletteManager::fetchAredl(bool forceRefresh, std::function<void(bool ok)> onDone) {
    std::string url = "https://api.aredl.net/v2/api/aredl/levels";
    ApiService::Options opts;
    opts.cacheKey = cachePath(DemonSource::AREDL);
    opts.forceRefresh = forceRefresh;

    m_fetching = true;
    ApiService::get()->fetchRaw(url, opts, [this, onDone = std::move(onDone)](std::optional<std::string> jsonStr) {
        m_fetching = false;
        if (!jsonStr) {
            if (onDone) onDone(false);
            return;
        }

        auto res = matjson::parse(*jsonStr);
        if (!res.isOk()) {
            if (onDone) onDone(false);
            return;
        }

        auto val = res.unwrap();
        auto arrRes = val.asArray();
        if (!arrRes.isOk()) {
            if (onDone) onDone(false);
            return;
        }

        m_entries.clear();
        for (const auto& item : arrRes.unwrap()) {
            DemonEntry entry;
            entry.name = item["name"].asString().unwrapOr("Unknown");
            entry.position = static_cast<int>(item["position"].asInt().unwrapOr(0));
            entry.levelID = static_cast<int>(item["level_id"].asInt().unwrapOr(0));
            entry.source = "AREDL";
            std::string status = item.contains("status") ? item["status"].asString().unwrapOr("") : "";
            entry.difficulty = formatAredlStatus(status);
            if (item.contains("two_player")) {
                entry.twoPlayer = item["two_player"].asBool().unwrapOr(false);
            }
            if (entry.levelID > 0) {
                m_entries.push_back(std::move(entry));
            }
        }

        m_loadedEntriesSource = DemonSource::AREDL;
        if (onDone) onDone(!m_entries.empty());
    });
}

void RouletteManager::openTargetLevel(std::function<void(bool ok)> onComplete) {
    if (!hasActiveTarget()) {
        if (onComplete) onComplete(false);
        return;
    }
    openLevelByID(m_activeTarget->levelID, std::move(onComplete));
}

void RouletteManager::openLevelByID(int levelID, std::function<void(bool ok)> onComplete) {
    LevelNavigator::get()->openLevel(levelID, std::move(onComplete));
}

void RouletteManager::onLevelCompletedSuccessfully() {
    if (!hasActiveTarget()) return;

    int goalPct = getGoalPercent();
    m_streak++;
    if (m_streak > m_bestStreak) {
        m_bestStreak = m_streak;
    }
    m_currentPercent = std::max(m_currentPercent, goalPct);

    std::string label = m_activeTarget
        ? fmt::format("{} (#{}) - {}% (Streak {})", m_activeTarget->name, m_activeTarget->position, goalPct, m_streak)
        : fmt::format("Level {} - {}% (Streak {})", getTargetLevelID(), goalPct, m_streak);
    m_history.push_back(std::move(label));

    if (m_progressionMode == ProgressionMode::IncrementalPercent) {
        if (m_requiredPercent < 100) {
            m_requiredPercent++;
            m_rouletteFinished = false;
        } else {
            m_requiredPercent = 100;
            m_rouletteFinished = true;
        }
    }

    m_activeTarget.reset();
    m_runActive = false;
    m_stopped = false;
    if (m_rouletteFinished) {
        archiveCurrentRun("100% Complete");
    }
    saveRun();
}

bool RouletteManager::reportAttemptProgress(int percent) {
    if (!hasActiveTarget()) return false;
    int clamped = std::clamp(percent, 0, 100);
    if (clamped > m_currentPercent) {
        m_currentPercent = clamped;
        if (m_progressionMode == ProgressionMode::IncrementalPercent) {
            int goal = getGoalPercent();
            if (goal < 100 && clamped >= goal) {
                onLevelCompletedSuccessfully();
                return true;
            }
        }
        saveRun();
    }
    return false;
}

void RouletteManager::stopRun() {
    if (hasActiveTarget() || m_streak > 0) {
        saveRun();
    }
    if (m_streak > 0 || !m_history.empty()) {
        archiveCurrentRun("Stopped");
    }
    m_activeTarget.reset();
    m_runActive = false;
    m_stopped = true;
    m_currentPercent = 0;
    saveActiveState();
    notifyListeners();
}

void RouletteManager::restartRun() {
    if (!m_rouletteFinished && (m_streak > 0 || !m_history.empty())) {
        archiveCurrentRun("Restarted");
    }
    m_activeTarget.reset();
    m_runActive = false;
    m_stopped = false;
    m_rouletteFinished = false;
    m_currentRunArchived = false;
    m_streak = 0;
    m_skipsUsed = 0;
    m_currentPercent = 0;
    m_requiredPercent = 1;
    m_rollIndex = 0;
    m_runSeedText.clear();
    m_runSeedHash = 0;
    ensureRunSeed();
    m_history.clear();
    saveActiveState();
    notifyListeners();
}

void RouletteManager::archiveCurrentRun(std::string const& outcome) {
    if (m_currentRunArchived || (m_streak <= 0 && m_history.empty())) {
        return;
    }

    ArchivedRun entry;
    entry.timestamp = formatLocalTimestamp();
    entry.outcome = outcome;
    entry.source = getSourceName();
    entry.mode = getProgressionModeName();
    entry.range = getRangeSummary();
    entry.seed = m_runSeedText;
    entry.streak = m_streak;
    entry.skipsUsed = m_skipsUsed;
    entry.goalPercent = getGoalPercent();
    entry.cleared = m_history;

    m_archive.insert(m_archive.begin(), std::move(entry));
    if (m_archive.size() > 25) {
        m_archive.resize(25);
    }
    m_currentRunArchived = true;
    saveArchive();
}

void RouletteManager::saveArchive() {
    std::vector<matjson::Value> arr;
    arr.reserve(m_archive.size());
    for (const auto& run : m_archive) {
        arr.push_back(archivedRunToJson(run));
    }
    Mod::get()->setSavedValue("run_archive", matjson::Value(std::move(arr)));
}

void RouletteManager::loadArchive() {
    m_archive.clear();
    auto val = Mod::get()->getSavedValue<matjson::Value>("run_archive", matjson::Value(nullptr));
    if (auto arr = val.asArray()) {
        for (const auto& item : arr.unwrap()) {
            if (auto parsed = archivedRunFromJson(item)) {
                m_archive.push_back(std::move(*parsed));
            }
        }
    }
}

bool RouletteManager::saveRun() {
    matjson::Value targetJson = m_activeTarget ? entryToJson(*m_activeTarget) : matjson::Value(nullptr);
    std::vector<matjson::Value> historyJson;
    for (const auto& h : m_history) {
        historyJson.emplace_back(h);
    }

    auto saved = matjson::makeObject({
        {"streak", m_streak},
        {"skips_used", m_skipsUsed},
        {"current_percent", m_currentPercent},
        {"required_percent", m_requiredPercent},
        {"roulette_finished", m_rouletteFinished},
        {"run_seed_text", m_runSeedText},
        {"run_seed_hash", static_cast<int64_t>(m_runSeedHash)},
        {"roll_index", static_cast<int64_t>(m_rollIndex)},
        {"progression_mode", getProgressionModeName()},
        {"source", getSourceName()},
        {"target", std::move(targetJson)},
        {"history", matjson::Value(std::move(historyJson))}
    });

    Mod::get()->setSavedValue("saved_run", saved);
    saveActiveState();
    notifyListeners();
    return true;
}

bool RouletteManager::loadSavedRun() {
    if (!hasSavedRun()) return false;

    auto saved = Mod::get()->getSavedValue<matjson::Value>("saved_run", matjson::Value(nullptr));
    if (!saved.isObject()) return false;

    m_streak = static_cast<int>(saved["streak"].asInt().unwrapOr(0));
    m_skipsUsed = std::max(0, static_cast<int>(saved["skips_used"].asInt().unwrapOr(0)));
    m_currentPercent = static_cast<int>(saved["current_percent"].asInt().unwrapOr(0));
    m_requiredPercent = std::clamp(
        static_cast<int>(saved["required_percent"].asInt().unwrapOr(1)),
        1,
        100
    );
    m_rouletteFinished = saved["roulette_finished"].asBool().unwrapOr(false);
    m_currentRunArchived = m_rouletteFinished;
    m_runSeedText = saved["run_seed_text"].asString().unwrapOr("");
    int64_t savedHash = saved["run_seed_hash"].asInt().unwrapOr(0);
    m_runSeedHash = savedHash != 0 ? static_cast<uint64_t>(savedHash) : (!m_runSeedText.empty() ? hashSeedFnv1a(m_runSeedText) : 0);
    m_rollIndex = static_cast<uint64_t>(std::max<int64_t>(0, saved["roll_index"].asInt().unwrapOr(0)));
    m_activeTarget = entryFromJson(saved["target"]);
    m_runActive = m_activeTarget.has_value();
    m_stopped = !m_runActive && !m_rouletteFinished;

    m_history.clear();
    if (auto arrRes = saved["history"].asArray()) {
        for (const auto& item : arrRes.unwrap()) {
            if (auto s = item.asString()) {
                m_history.push_back(s.unwrap());
            }
        }
    }

    if (auto savedMode = saved["progression_mode"].asString()) {
        std::string modeName = savedMode.unwrap();
        if (modeName == "Completion" || modeName == "% At A Time") {
            Mod::get()->setSettingValue("progression-mode", modeName);
        }
    }
    if (auto savedSrc = saved["source"].asString()) {
        std::string srcName = savedSrc.unwrap();
        if (srcName == "AREDL" || srcName == "Pointercrate") {
            Mod::get()->setSettingValue("source", srcName);
        }
    }
    syncSettings();

    saveActiveState();
    notifyListeners();
    return true;
}

bool RouletteManager::hasSavedRun() const {
    auto saved = Mod::get()->getSavedValue<matjson::Value>("saved_run", matjson::Value(nullptr));
    if (!saved.isObject()) return false;
    bool hasTarget = saved.contains("target") && saved["target"].isObject();
    int savedStreak = static_cast<int>(saved["streak"].asInt().unwrapOr(0));
    return hasTarget || savedStreak > 0;
}

void RouletteManager::saveActiveState() {
    auto* mod = Mod::get();
    mod->setSavedValue("streak", m_streak);
    mod->setSavedValue("best_streak", m_bestStreak);
    mod->setSavedValue("skips_used", m_skipsUsed);
    mod->setSavedValue("current_percent", m_currentPercent);
    mod->setSavedValue("required_percent", m_requiredPercent);
    mod->setSavedValue("roulette_finished", m_rouletteFinished);
    mod->setSavedValue("current_run_archived", m_currentRunArchived);
    mod->setSavedValue("run_active", m_runActive);
    mod->setSavedValue("stopped", m_stopped);
    mod->setSavedValue("run_seed_text", m_runSeedText);
    mod->setSavedValue("run_seed_hash", static_cast<int64_t>(m_runSeedHash));
    mod->setSavedValue("roll_index", static_cast<int64_t>(m_rollIndex));
    mod->setSavedValue("history", m_history);
    mod->setSavedValue("target_level_id", m_activeTarget ? m_activeTarget->levelID : 0);
    mod->setSavedValue("active_target", m_activeTarget ? entryToJson(*m_activeTarget) : matjson::Value(nullptr));
}

void RouletteManager::loadActiveState() {
    auto* mod = Mod::get();
    m_streak = mod->getSavedValue<int>("streak", 0);
    m_bestStreak = std::max(m_streak, mod->getSavedValue<int>("best_streak", 0));
    m_skipsUsed = std::max(0, mod->getSavedValue<int>("skips_used", 0));
    m_currentPercent = mod->getSavedValue<int>("current_percent", 0);
    m_requiredPercent = std::clamp(mod->getSavedValue<int>("required_percent", 1), 1, 100);
    m_rouletteFinished = mod->getSavedValue<bool>("roulette_finished", false);
    m_currentRunArchived = mod->getSavedValue<bool>("current_run_archived", false);
    m_runActive = mod->getSavedValue<bool>("run_active", false);
    m_stopped = mod->getSavedValue<bool>("stopped", false);
    m_runSeedText = mod->getSavedValue<std::string>("run_seed_text", "");
    int64_t savedHash = mod->getSavedValue<int64_t>("run_seed_hash", 0);
    m_runSeedHash = savedHash != 0 ? static_cast<uint64_t>(savedHash) : (!m_runSeedText.empty() ? hashSeedFnv1a(m_runSeedText) : 0);
    m_rollIndex = static_cast<uint64_t>(std::max<int64_t>(0, mod->getSavedValue<int64_t>("roll_index", 0)));
    m_history = mod->getSavedValue<std::vector<std::string>>("history", {});

    auto targetVal = mod->getSavedValue<matjson::Value>("active_target", matjson::Value(nullptr));
    m_activeTarget = entryFromJson(targetVal);
    if (!m_activeTarget) {
        int legacyID = mod->getSavedValue<int>("target_level_id", 0);
        if (legacyID > 0) {
            DemonEntry fallback;
            fallback.levelID = legacyID;
            fallback.name = fmt::format("Level {}", legacyID);
            fallback.source = getSourceName();
            fallback.difficulty = "Extreme Demon";
            m_activeTarget = fallback;
            m_runActive = true;
        } else {
            m_runActive = false;
        }
    }
}

std::string RouletteManager::buildSummaryMarkdown() const {
    std::string seedLine = m_runSeedText.empty() ? "Auto" : m_runSeedText;
    std::string out = fmt::format(
        "**List:** {} ({})\n"
        "**Mode:** {} | **Seed:** `{}`\n"
        "**Streak:** {} (Best: {})\n"
        "**Goal:** {}% | **Skips Used:** {}\n",
        getSourceName(),
        getRangeSummary(),
        getProgressionModeName(),
        seedLine,
        m_streak,
        m_bestStreak,
        getGoalPercent(),
        m_skipsUsed
    );

    if (m_activeTarget) {
        out += fmt::format(
            "**Current Target:** #{} {} ({}%)\n",
            m_activeTarget->position,
            m_activeTarget->name,
            m_currentPercent
        );
    }

    out += "\n### Cleared Demons\n";
    if (m_history.empty()) {
        out += "- *No demons cleared yet.*\n";
    } else {
        for (size_t i = 0; i < m_history.size(); ++i) {
            out += fmt::format("{}. {}\n", i + 1, m_history[i]);
        }
    }

    out += "\n### Finished Run Archive\n";
    if (m_archive.empty()) {
        out += "- *No past runs archived yet.*\n";
    } else {
        for (size_t i = 0; i < m_archive.size(); ++i) {
            const auto& r = m_archive[i];
            std::string rSeed = r.seed.empty() ? "-" : r.seed;
            out += fmt::format(
                "{}. **[{}]** {} | {} ({}) | Streak **{}**, Skips {}, Goal {}% | Seed `{}` ({})\n",
                i + 1,
                r.outcome,
                r.source,
                r.mode,
                r.range,
                r.streak,
                r.skipsUsed,
                r.goalPercent,
                rSeed,
                r.timestamp
            );
        }
    }
    return out;
}

std::string RouletteManager::buildSummaryPlainText() const {
    std::string seedLine = m_runSeedText.empty() ? "Auto" : m_runSeedText;
    std::string out = fmt::format(
        "Demon Roulette ({} | {} | {} | Seed: {})\n"
        "Streak: {} (Best: {}) | Goal: {}% | Skips: {}\n",
        getSourceName(),
        getRangeSummary(),
        getProgressionModeName(),
        seedLine,
        m_streak,
        m_bestStreak,
        getGoalPercent(),
        m_skipsUsed
    );
    if (!m_history.empty()) {
        out += "Cleared:\n";
        for (size_t i = 0; i < m_history.size(); ++i) {
            out += fmt::format("{}. {}\n", i + 1, m_history[i]);
        }
    }
    return out;
}
