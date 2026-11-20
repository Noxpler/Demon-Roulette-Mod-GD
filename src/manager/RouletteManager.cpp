#include "RouletteManager.hpp"
#include "DemonApi.hpp"
#include <Geode/loader/Log.hpp>
#include <Geode/utils/random.hpp>

using namespace geode::prelude;

RouletteManager* RouletteManager::get() {
    static RouletteManager instance;
    return &instance;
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
        int previousID = m_activeTarget ? m_activeTarget->levelID : 0;        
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

        m_activeTarget = *pool[utils::random::generate<size_t>(0, pool.size())];
        if (onDone) onDone(m_activeTarget);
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