#include "DemonApi.hpp"
#include <Geode/loader/Loader.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

using namespace geode::prelude;

DemonApi* DemonApi::get() {
    static DemonApi instance;
    return &instance;
}

void DemonApi::fetchJson(const std::string& url, std::function<void(std::optional<matjson::Value>)> callback) {
    std::string userAgent = fmt::format("Demon Roulette/{}", Mod::get()->getVersion().toNonVString());

    geode::async::runtime().spawnBlocking<void>([url, userAgent, callback = std::move(callback)]() mutable {
    auto response = geode::utils::web::WebRequest()
        .userAgent(userAgent)
        .header("Accept", "application/json")
        .timeout(std::chrono::seconds(15))
        .getSync(url);

    std::optional<matjson::Value> result;
    if (!response.ok()) {
        log::warn("HTTP {} failed: {}", response.code(), response.errorMessage());
    } else if (auto json = response.json(); json.isErr()) {
        log::warn("Invalid JSON: {}", json.unwrapErr());
    } else {
        result = json.unwrap();
    }

    geode::queueInMainThread([callback = std::move(callback), result = std::move(result)]() mutable {
        if (callback) callback(std::move(result));
    });
    
    });
}