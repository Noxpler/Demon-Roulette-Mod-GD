#pragma once

#include "RunData.hpp"
#include "RunSave.hpp"
#include <Geode/Geode.hpp>
#include <Geode/loader/Event.hpp>

#include <functional>
#include <optional>
#include <string>
#include <vector>

class RouletteManager {
public:
    static RouletteManager* get();

    void syncSettings();
    DemonSource getSource() const { return m_source; }
    std::string getSourceName() const;
    ProgressionMode getProgressionMode() const { return m_progressionMode; }
    std::string getModeName() const;
    bool isIncludeTwoPlayer() const { return m_includeTwoPlayer; }
    bool isExcludeCompleted() const { return m_excludeCompleted; }
    bool isStrictMode() const { return m_strictMode; }
    bool isWheelSfxEnabled() const { return m_wheelSfx; }
    bool isInLevelHudEnabled() const { return m_inLevelHud; }
    const std::string& getHudCorner() const { return m_hudCorner; }
    float getHudScale() const { return m_hudScale; }
    const std::string& getRunSeed() const { return m_run.runSeedText; }
    std::string getRangeSummary() const;
    bool shouldAutoNavigate() const { return m_autoNavigate; }

    const std::vector<DemonEntry>& getEntries() const { return m_entries; }
    std::vector<DemonEntry> makeReel(const DemonEntry& chosen, size_t count) const;
    bool isFetching() const { return m_fetching; }
    bool isSpinning() const { return m_spinning; }

    void spin(std::function<void(std::optional<DemonEntry>)> onSettled, bool forceRefresh = false);
    void refreshList(std::function<void(bool ok)> onDone = nullptr);
    void openTargetLevel(std::function<void(bool ok)> onDone = nullptr);

    void completeTarget();
    bool updatePercent(int percent, bool saveNow = false);
    void flushSave();

    void stopRun();
    void restartRun();
    bool saveRun();
    bool loadSavedRun();
    bool hasSavedRun() const;

    bool isStopped() const { return m_run.stopped; }
    bool isRouletteFinished() const { return m_run.rouletteFinished; }
    int getStreak() const { return m_run.streak; }
    int getBestStreak() const { return m_run.bestStreak; }
    int getSkipsUsed() const { return m_run.skipsUsed; }
    int getCurrentPercent() const { return m_run.currentPercent; }
    int getGoalPercent() const;

    std::string summaryMarkdown() const;
    std::string summaryText() const;

    const std::optional<DemonEntry>& getActiveTarget() const { return m_run.activeTarget; }
    int getTargetLevelID() const { return m_run.activeTarget ? m_run.activeTarget->levelID : 0; }
    bool hasActiveTarget() const { return m_run.activeTarget.has_value() && m_run.activeTarget->levelID > 0; }

    void setNeighbors(int targetID, const DemonEntry& left, const DemonEntry& right);
    bool getNeighbors(int targetID, DemonEntry& outLeft, DemonEntry& outRight) const;

private:
    RouletteManager();
    ~RouletteManager();

    void initSeed();
    void resetRunFields();
    void archiveRun(const std::string& outcome);
    bool inPool(const DemonEntry& entry, GameLevelManager* glm) const;

    void loadList(DemonSource src, bool forceRefresh, std::function<void(bool ok)> onDone);
    void fetchList(DemonSource src, bool forceRefresh, std::function<void(bool ok)> onDone);
    std::optional<DemonEntry> pickRandom() const;

    std::vector<DemonEntry> m_entries;
    std::optional<DemonSource> m_loadedSource;
    DemonSource m_source = DemonSource::AREDL;
    bool m_fetching = false;
    bool m_spinning = false;

    ProgressionMode m_progressionMode = ProgressionMode::Completion;
    bool m_includeTwoPlayer = true;
    bool m_excludeCompleted = false;
    bool m_strictMode = false;
    bool m_wheelSfx = true;
    bool m_inLevelHud = true;
    std::string m_hudCorner = "Top-Left";
    float m_hudScale = 0.32f;
    std::string m_settingSeed;
    bool m_allLevels = true;
    std::string m_rankPreset = "All Levels";
    int m_rangeStart = 1;
    int m_rangeEnd = 150;
    bool m_autoNavigate = true;

    RunState m_run;
    std::vector<ArchivedRun> m_archive;

    int m_spinID = 0;
    DemonEntry m_spinLeft;
    DemonEntry m_spinRight;

    geode::ListenerHandle m_settingsListener;
};
