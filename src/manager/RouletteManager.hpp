#pragma once

#include <Geode/Geode.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

struct ArchivedRun {
    std::string timestamp;
    std::string outcome;
    std::string source;
    std::string mode;
    std::string range;
    std::string seed;
    int streak = 0;
    int skipsUsed = 0;
    int goalPercent = 100;
    std::vector<std::string> cleared;
};

struct DemonEntry {
    std::string name;
    int levelID = 0;
    int position = 0;
    bool twoPlayer = false;
    std::string difficulty;
    std::string source;
};

enum class DemonSource : uint8_t {
    Pointercrate,
    AREDL,
};

enum class ProgressionMode : uint8_t {
    Completion,
    IncrementalPercent,
};

enum class RouletteState : uint8_t {
    Idle,
    Fetching,
    Spinning,
    Settled,
};

class RouletteManager {
public:
    static RouletteManager* get();

    void syncSettings();
    DemonSource getSource() const { return m_source; }
    std::string getSourceName() const;
    ProgressionMode getProgressionMode() const { return m_progressionMode; }
    std::string getProgressionModeName() const;
    bool isIncludeTwoPlayer() const { return m_includeTwoPlayer; }
    bool isExcludeCompleted() const { return m_excludeCompleted; }
    bool isStrictMode() const { return m_strictMode; }
    bool isWheelSfxEnabled() const { return m_wheelSfx; }
    bool isInLevelHudEnabled() const { return m_inLevelHud; }
    const std::string& getHudCorner() const { return m_hudCorner; }
    float getHudScale() const { return m_hudScale; }
    const std::string& getRunSeed() const { return m_runSeedText; }
    bool isAllLevels() const { return m_allLevels; }
    const std::string& getRankPreset() const { return m_rankPreset; }
    std::string getRangeSummary() const;
    int getRangeStart() const { return m_rangeStart; }
    int getRangeEnd() const { return m_rangeEnd; }
    bool shouldAutoNavigate() const { return m_autoNavigate; }

    int addStateListener(std::function<void()> cb);
    void removeStateListener(int token);

    const std::vector<DemonEntry>& getEntries() const { return m_entries; }
    std::vector<DemonEntry> getFilteredEntries() const;
    bool isFetching() const { return m_fetching; }
    RouletteState getState() const { return m_state; }

    void spin(std::function<void(std::optional<DemonEntry>)> onSettled, bool forceRefresh = false);
    void refreshList(std::function<void(bool ok)> onDone = nullptr);

    void openTargetLevel(std::function<void(bool ok)> onComplete = nullptr);
    void openLevelByID(int levelID, std::function<void(bool ok)> onComplete = nullptr);

    void onLevelCompletedSuccessfully();
    bool reportAttemptProgress(int percent);

    void stopRun();
    void restartRun();
    bool saveRun();
    bool loadSavedRun();
    bool hasSavedRun() const;

    bool isRunActive() const { return m_runActive; }
    bool isStopped() const { return m_stopped; }
    bool isRouletteFinished() const { return m_rouletteFinished; }
    int getStreak() const { return m_streak; }
    int getBestStreak() const { return m_bestStreak; }
    int getSkipsUsed() const { return m_skipsUsed; }
    int getCurrentPercent() const { return m_currentPercent; }
    int getRequiredPercent() const;
    int getGoalPercent() const;
    const std::vector<std::string>& getHistory() const { return m_history; }
    const std::vector<ArchivedRun>& getArchivedRuns() const { return m_archive; }
    std::string buildSummaryMarkdown() const;
    std::string buildSummaryPlainText() const;

    const std::optional<DemonEntry>& getActiveTarget() const { return m_activeTarget; }
    int getTargetLevelID() const { return m_activeTarget ? m_activeTarget->levelID : 0; }
    bool hasActiveTarget() const { return m_runActive && m_activeTarget.has_value() && m_activeTarget->levelID > 0; }

private:
    RouletteManager();
    ~RouletteManager();

    void notifyListeners();
    void saveActiveState();
    void loadActiveState();
    void ensureRunSeed();
    void archiveCurrentRun(std::string const& outcome);
    void saveArchive();
    void loadArchive();

    void loadList(DemonSource src, bool forceRefresh, std::function<void(bool ok)> onDone);
    void fetchPointercrate(bool forceRefresh, std::function<void(bool ok)> onDone);
    void fetchAredl(bool forceRefresh, std::function<void(bool ok)> onDone);

    std::string cachePath(DemonSource src) const;
    std::optional<DemonEntry> pickRandom() const;

    static RouletteManager* s_instance;

    std::vector<DemonEntry> m_entries;
    std::optional<DemonSource> m_loadedEntriesSource;
    DemonSource m_source = DemonSource::AREDL;
    RouletteState m_state = RouletteState::Idle;
    bool m_fetching = false;

    ProgressionMode m_progressionMode = ProgressionMode::Completion;
    bool m_includeTwoPlayer = true;
    bool m_excludeCompleted = false;
    bool m_strictMode = false;
    bool m_wheelSfx = true;
    bool m_inLevelHud = true;
    std::string m_hudCorner = "Top-Left";
    float m_hudScale = 0.32f;
    std::string m_configuredSeed;
    bool m_allLevels = true;
    std::string m_rankPreset = "All Levels";
    int m_rangeStart = 1;
    int m_rangeEnd = 150;
    bool m_autoNavigate = true;

    bool m_runActive = false;
    bool m_stopped = false;
    bool m_rouletteFinished = false;
    bool m_currentRunArchived = false;
    int m_streak = 0;
    int m_bestStreak = 0;
    int m_skipsUsed = 0;
    int m_currentPercent = 0;
    int m_requiredPercent = 1;
    std::string m_runSeedText;
    uint64_t m_runSeedHash = 0;
    uint64_t m_rollIndex = 0;
    std::vector<std::string> m_history;
    std::vector<ArchivedRun> m_archive;
    std::optional<DemonEntry> m_activeTarget;

    int m_nextListenerToken = 1;
    std::vector<std::pair<int, std::function<void()>>> m_listeners;
};
