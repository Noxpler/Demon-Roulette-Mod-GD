#include "RouletteManager.hpp"
#include "DemonApi.hpp"
#include <Geode/loader/Log.hpp>

using namespace geode::prelude;

RouletteManager* RouletteManager::get() {
    static RouletteManager instance;
    return &instance;
}

void RouletteManager::fetchRouletteData(std::function<void(bool ok)> callback) {
    if (m_isFetching) {
        log::warn("Already fetching roulette data");
        if (callback) callback(false);
        return;
    }
    m_isFetching = true;

    DemonApi::get()->fetchJson("https://api.aredl.net/v2/api/aredl/levels", [this, callback = std::move(callback)](std::optional<matjson::Value> json) { // AREDL API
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