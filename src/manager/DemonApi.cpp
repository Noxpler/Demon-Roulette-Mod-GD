#include "DemonApi.hpp"
#include <Geode/loader/Loader.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>
#include <asp/fs.hpp>
#include <vector>

using namespace geode::prelude;

namespace {
    std::optional<matjson::Value> readCache(const asp::fs::PathView path, int maxAgeSec) {
        if (!asp::fs::exists(path)) return std::nullopt;

        if (maxAgeSec > 0) {
            auto meta = asp::fs::metadata(path);
            if (meta.isOk() && meta.unwrap().modifiedAt && meta.unwrap().modifiedAt->elapsed() > asp::Duration::fromSecs(maxAgeSec)) {
                return std::nullopt; // older than 1h
            }
        }

        auto par = utils::file::readJson(path);
            if (par.isOk() && par.unwrap().isArray()) {return par.unwrap();}
        return std::nullopt;
    }
}

DemonApi* DemonApi::get() {
    static DemonApi instance;
    return &instance;
}

void DemonApi::fetchJson(const std::string& url, const std::string& cacheFile, bool forceRefresh, std::function<void(std::optional<matjson::Value>)> callback) {
    auto* mod = Mod::get();
    asp::fs::Path cachePath = mod->getSaveDir() / cacheFile;

    if (!forceRefresh) {
        if (auto cached = readCache(cachePath, 3600)) {
            if (callback) callback(std::move(*cached));
            return;
        }
    }

    std::string userAgent = fmt::format("Demon Roulette/{}", Mod::get()->getVersion().toNonVString());

    geode::async::runtime().spawnBlocking<void>([url, cachePath, userAgent, callback = std::move(callback)]() mutable {
    auto response = geode::utils::web::WebRequest()
        .userAgent(userAgent)
        .header("Accept", "application/json")
        .timeout(asp::Duration::fromSecs(15))
        .getSync(url);

    std::optional<matjson::Value> result;
    if (response.ok()) {
        if (auto json = response.json(); json.isOk() && json.unwrap().isArray()) {
            result = json.unwrap();
            (void)utils::file::writeStringSafe(cachePath, result->dump(matjson::NO_INDENTATION));
        }
    } else {
        log::warn("HTTP {} failed: {}", response.code(), response.errorMessage());
    }

    if (!result) {
        result = readCache(cachePath, 0);
    }

    geode::queueInMainThread([callback = std::move(callback), result = std::move(result)]() mutable {
        if (callback) callback(std::move(result));
    });
    
    });
}

void DemonApi::fetchPagedJson(
    const std::string& baseUrl,
    int pageSize,
    int maxPages,
    const std::string& cacheFile,
    bool forceRefresh,
    std::function<void(std::optional<matjson::Value>)> callback
) {
    auto* mod = Mod::get();
    asp::fs::Path cachePath = mod->getSaveDir() / cacheFile;

    if (!forceRefresh) {
        if (auto cached = readCache(cachePath, 3600)) {
            if (callback) callback(std::move(*cached));
            return;
        }
    }

    std::string userAgent = fmt::format("Demon Roulette/{}", mod->getVersion().toNonVString());

    geode::async::runtime().spawnBlocking<void>([baseUrl, pageSize, maxPages, cachePath, userAgent, callback = std::move(callback)]() mutable {
        std::vector<matjson::Value> all;
        int after = 0;
        bool failed = false;

        for (int page = 0; page < maxPages; ++page) {
            std::string pageUrl = fmt::format("{}?limit={}&after={}", baseUrl, pageSize, after);
            auto response = geode::utils::web::WebRequest()
                .userAgent(userAgent)
                .header("Accept", "application/json")
                .timeout(asp::Duration::fromSecs(15))
                .getSync(pageUrl);

            if (!response.ok()) {
                log::warn("HTTP {} failed on {}: {}", response.code(), pageUrl, response.errorMessage());
                failed = true;
                break;
            }

            auto json = response.json();
            if (json.isErr()) {
                failed = true;
                break;
            }

            auto arrRes = json.unwrap().asArray();
            if (arrRes.isErr()) {
                failed = true;
                break;
            }

            const auto& arr = arrRes.unwrap();
            int maxPos = after;
            for (const auto& item : arr) {
                int pos = item["position"].as<int>().unwrapOr(0);
                if (pos > maxPos) maxPos = pos;
                all.push_back(item);
            }

            if (static_cast<int>(arr.size()) < pageSize || maxPos <= after) {
                break;
            }
            after = maxPos;
        }

        std::optional<matjson::Value> result;
        if (!failed && !all.empty()) {
            result = matjson::Value(all);
            (void)utils::file::writeStringSafe(cachePath, result->dump(matjson::NO_INDENTATION));
        } else {
            result = readCache(cachePath, 0); // fallback to older cache if a page failed
        }

        geode::queueInMainThread([callback = std::move(callback), result = std::move(result)]() mutable {
            if (callback) callback(std::move(result));
        });
    });
}