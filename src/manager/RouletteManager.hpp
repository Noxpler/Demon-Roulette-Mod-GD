#pragma once
#include "RunData.hpp"
#include <functional>
#include <vector>

class RouletteManager {
    public:
        static RouletteManager* get();

        void fetchRouletteData(std::function<void(bool ok)> callback);
        size_t getRouletteDataCount() const { return m_rouletteData.size(); }

    private:
        std::vector<DemonEntry> m_rouletteData;
        bool m_isFetching = false;
};