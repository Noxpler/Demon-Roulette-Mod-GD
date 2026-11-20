#pragma once
#include "RunData.hpp"
#include <functional>
#include <vector>
#include <optional>

class RouletteManager {
    public:
        static RouletteManager* get();

        void spin(std::function<void(std::optional<DemonEntry>)> onDone);
        const std::optional<DemonEntry>& getActiveTarget() const {return m_activeTarget;}

        void fetchRouletteData(std::function<void(bool ok)> callback, bool forceRefresh = false);
        size_t getRouletteDataCount() const { return m_rouletteData.size(); }

    private:
        std::vector<DemonEntry> m_rouletteData;
        std::optional<DemonEntry> m_activeTarget;
        bool m_isFetching = false;
};