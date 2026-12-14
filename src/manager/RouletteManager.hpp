#pragma once
#include "RunData.hpp"
#include <functional>
#include <vector>
#include <optional>

class GameLevelManager;

class RouletteManager {
    public:
        static RouletteManager* get();

        void spin(std::function<void(std::optional<DemonEntry>)> onDone);
        const std::optional<DemonEntry>& getActiveTarget() const {return m_run.activeTarget;}

        void fetchRouletteData(std::function<void(bool ok)> callback, bool forceRefresh = false);
        size_t getRouletteDataCount() const { return m_rouletteData.size(); }

        void reportProgress(int levelID, int percent);
        int getGoalPercent() const;
        int getCurrentPercent() const {return m_run.currentPercent;}
        int getStreak() const {return m_run.streak;}
        int getBestStreak() const {return m_run.bestStreak;}
        bool isRouletteFinished() const {return m_run.rouletteFinished;}

        void stopRun();
        static constexpr int kSaveSlotCount = 3;
        void saveManualSnapshot(int slot = 1);
        bool loadManualSnapshot(int slot = 1);
        bool clearSavedSlot(int slot);
        bool hasSavedRun(int slot = 1) const;
        bool hasAnySavedRun() const;
        std::string getSaveSlotSummary(int slot) const;
        void restartRun();

        void syncSettings();
        const std::string& getSource() const { return m_source; }
        bool isStrictMode() const { return m_strictMode; }
        bool canSkip() const;
        int getSkipsUsed() const { return m_run.skipsUsed; }
        int getMaxSkips() const { return m_maxSkips;}

        void recordAttempt(int levelID);
        void addPlayTime(int levelID, int seconds, bool save = false);
        const std::string& getRunSeed() const { return m_run.runSeed; }
        int getTotalAttempts() const { return m_run.totalAttempts; }
        int getTotalDurationSec() const { return m_run.totalDurationSec; }

        std::vector<DemonEntry> buildSpinCards(const DemonEntry& winner) const;

        void setWheelNeighbors(std::optional<DemonEntry> left, std::optional<DemonEntry> right);
        const std::optional<DemonEntry>& getLeftCard() const { return m_leftCard; }
        const std::optional<DemonEntry>& getRightCard() const { return m_rightCard; }

        std::string summaryMarkdown() const;
        std::string summaryText() const;

        bool hasActiveRun() const { return m_run.activeTarget.has_value() || m_run.streak > 0 || m_run.rouletteFinished; }
        const std::string& getRunSource() const { return m_run.source.empty() ? m_source : m_run.source; }
        const std::string& getRunMode() const { return m_run.mode.empty() ? m_progressionMode : m_run.mode; }
        const std::vector<ClearedDemon>& getCurrentHistory() const { return m_run.history; }

    private:
        RouletteManager();
        ~RouletteManager();

        void saveActiveRun();

        std::string m_source = "AREDL";
        std::string m_loadedSource;
        std::string m_progressionMode = "% At A Time";
        bool m_strictMode = false;

        std::vector<DemonEntry> m_rouletteData;
        RunState m_run;
        bool m_isFetching = false;

        bool inPool(const DemonEntry& e, GameLevelManager* glm) const;

        std::optional<DemonEntry> m_leftCard;
        std::optional<DemonEntry> m_rightCard;

        int m_rangeStart = 1;
        int m_rangeEnd = 150;
        bool m_allLevels = true;
        bool m_includeTwoPlayer = true;
        bool m_excludeCompleted = false;
        bool m_noRepeatPool = false;
        int m_maxSkips = 0;
        int m_percentStart = 0;
        int m_percentStep = 1;

        void archiveCurrentRun();
};