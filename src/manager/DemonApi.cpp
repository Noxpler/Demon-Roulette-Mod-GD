#include "DemonApi.hpp"

#include <Geode/loader/Mod.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/web.hpp>
#include <matjson.hpp>

#include <chrono>
#include <vector>

using namespace geode;

namespace {

constexpr int CACHE_TTL_SEC = 3600;
constexpr int TIMEOUT_SEC = 15;

bool hasArrayItems(const std::string& body) {
    auto first = body.find_first_not_of(" \t\r\n");
    if (first == std::string::npos || body[first] != '[') return false;
    auto second = body.find_first_not_of(" \t\r\n", first + 1);
    return second != std::string::npos && body[second] != ']';
}

std::optional<std::string> readCache(const std::filesystem::path& path, int ttlSeconds) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return std::nullopt;

    if (ttlSeconds > 0) {
        auto writeTime = std::filesystem::last_write_time(path, ec);
        if (!ec && (std::filesystem::file_time_type::clock::now() - writeTime) > std::chrono::seconds(ttlSeconds)) {
            return std::nullopt;
        }
    }

    auto body = utils::file::readString(path).ok();
    if (body && hasArrayItems(*body)) {
        return body;
    }
    return std::nullopt;
}

void writeCache(const std::filesystem::path& path, const std::string& body) {
    if (hasArrayItems(body)) {
        (void)utils::file::writeString(path, body);
    }
}

bool prepareRequest(const std::string& cacheKey,
                    bool forceRefresh,
                    const std::function<void(std::optional<std::string>)>& onDone,
                    std::filesystem::path& outCachePath,
                    std::string& outUserAgent) {
    auto* mod = Mod::get();
    outCachePath = mod->getSaveDir() / cacheKey;
    if (!forceRefresh) {
        if (auto cached = readCache(outCachePath, CACHE_TTL_SEC)) {
            if (onDone) onDone(std::move(*cached));
            return false;
        }
    }
    outUserAgent = fmt::format("DemonRoulette-Geode/{}", mod->getVersion().toNonVString());
    return true;
}

std::optional<std::string> httpGet(const std::string& url, const std::string& userAgent) {
    auto res = utils::web::WebRequest()
        .userAgent(userAgent)
        .header("Accept", "application/json")
        .timeout(std::chrono::seconds(TIMEOUT_SEC))
        .getSync(url);

    if (!res.ok()) {
        log::warn("HTTP GET failed for {} (code={}): {}", url, res.code(), res.errorMessage());
        return std::nullopt;
    }

    return res.string().ok();
}

void finishResponse(const std::filesystem::path& cachePath,
                    std::optional<std::string> body,
                    std::function<void(std::optional<std::string>)> onDone) {
    if (body && hasArrayItems(*body)) {
        writeCache(cachePath, *body);
    } else {
        body = readCache(cachePath, 0);
    }

    queueInMainThread([onDone = std::move(onDone), body = std::move(body)]() mutable {
        if (onDone) onDone(std::move(body));
    });
}

}

DemonApi* DemonApi::get() {
    static DemonApi instance;
    return &instance;
}

void DemonApi::fetch(const std::string& url,
                     const std::string& cacheKey,
                     bool forceRefresh,
                     std::function<void(std::optional<std::string>)> onDone) {
    std::filesystem::path cachePath;
    std::string userAgent;
    if (!prepareRequest(cacheKey, forceRefresh, onDone, cachePath, userAgent)) {
        return;
    }

    async::runtime().spawnBlocking<void>([url, userAgent, cachePath, onDone = std::move(onDone)]() mutable {
        auto body = httpGet(url, userAgent);
        finishResponse(cachePath, std::move(body), std::move(onDone));
    });
}

void DemonApi::fetchPaged(const std::string& baseUrl,
                          int pageSize,
                          int maxPages,
                          const std::string& cacheKey,
                          bool forceRefresh,
                          std::function<void(std::optional<std::string>)> onDone) {
    std::filesystem::path cachePath;
    std::string userAgent;
    if (!prepareRequest(cacheKey, forceRefresh, onDone, cachePath, userAgent)) {
        return;
    }

    async::runtime().spawnBlocking<void>([baseUrl, userAgent, pageSize, maxPages, cachePath, onDone = std::move(onDone)]() mutable {
        std::vector<matjson::Value> all;
        int after = 0;

        for (int page = 0; page < maxPages; ++page) {
            char sep = (baseUrl.find('?') == std::string::npos) ? '?' : '&';
            std::string pageUrl = fmt::format("{}{}limit={}&after={}", baseUrl, sep, pageSize, after);

            auto body = httpGet(pageUrl, userAgent);
            if (!body) break;

            auto parsed = matjson::parse(*body).ok();
            if (!parsed) break;

            auto arrRes = parsed->asArray();
            if (!arrRes.isOk() || (*arrRes).empty()) break;

            int lastPos = after;
            for (const auto& item : *arrRes) {
                all.push_back(item);
                int pos = item["position"].as<int>().unwrapOr(0);
                if (pos > lastPos) lastPos = pos;
            }

            if (static_cast<int>((*arrRes).size()) < pageSize || lastPos <= after) {
                break;
            }
            after = lastPos;
        }

        std::optional<std::string> finalStr;
        if (!all.empty()) {
            finalStr = matjson::Value(all).dump(matjson::NO_INDENTATION);
        }
        finishResponse(cachePath, std::move(finalStr), std::move(onDone));
    });
}
