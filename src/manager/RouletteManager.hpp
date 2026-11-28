#pragma once
#include "RunData.hpp"
#include <functional>
#include <vector>
#include <optional>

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
        void saveManualSnapshot();
        bool loadManualSnapshot();
        bool hasSavedRun() const;
        void restartRun();

    private:
        RouletteManager();
        ~RouletteManager();

        void saveActiveRun();

        std::vector<DemonEntry> m_rouletteData;
        RunState m_run;
        bool m_isFetching = false;
};