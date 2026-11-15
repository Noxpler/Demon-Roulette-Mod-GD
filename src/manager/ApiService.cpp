#include "ApiService.hpp"

#include <Geode/loader/Mod.hpp>
#include <Geode/utils/file.hpp>
#include <matjson.hpp>

#include <chrono>
#include <thread>
#include <vector>

using namespace geode;

ApiService::ApiService() = default;
ApiService::~ApiService() = default;

ApiService* ApiService::get() {
    static ApiService instance;
    return &instance;
}

static bool isNonEmptyJsonArray(const std::string& body) {
    auto res = matjson::parse(body);
    if (!res.isOk()) return false;
    auto val = res.unwrap();
    if (!val.isArray()) return false;
    auto arrRes = val.asArray();
    return arrRes.isOk() && !arrRes.unwrap().empty();
}

std::optional<std::string> ApiService::readValidCache(const std::filesystem::path& path, int ttlSeconds) const {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) return std::nullopt;

    if (ttlSeconds > 0) {
        auto writeTime = std::filesystem::last_write_time(path, ec);
        if (!ec) {
            auto age = std::filesystem::file_time_type::clock::now() - writeTime;
            if (age > std::chrono::seconds(ttlSeconds)) {
                return std::nullopt;
            }
        }
    }

    auto res = utils::file::readString(path);
    if (res.isOk()) {
        std::string content = res.unwrap();
        if (isNonEmptyJsonArray(content)) {
            return content;
        }
    }
    return std::nullopt;
}

void ApiService::writeCache(const std::filesystem::path& path, const std::string& body) const {
    if (isNonEmptyJsonArray(body)) {
        (void)utils::file::writeString(path, body);
    }
}

std::optional<std::string> ApiService::performGetSync(const std::string& url, int timeoutSeconds) const {
    auto res = utils::web::WebRequest()
        .userAgent("DemonRoulette-Geode/1.1.0")
        .header("Accept", "application/json")
        .timeout(std::chrono::seconds(timeoutSeconds))
        .getSync(url);

    if (!res.ok()) {
        log::warn("HTTP request failed for {} (code={}): {}", url, res.code(), res.errorMessage());
        return std::nullopt;
    }

    if (auto strRes = res.string()) {
        return strRes.unwrap();
    }
    return std::nullopt;
}

void ApiService::fetchRaw(const std::string& url,
                          const Options& opts,
                          std::function<void(std::optional<std::string>)> onDone) {
    auto cachePath = Mod::get()->getSaveDir() / opts.cacheKey;

    if (!opts.forceRefresh) {
        if (auto cached = readValidCache(cachePath, opts.cacheTtlSeconds)) {
            if (onDone) onDone(std::move(*cached));
            return;
        }
    }

    std::thread([this, url, cachePath, opts, onDone = std::move(onDone)]() {
        auto body = performGetSync(url, opts.timeoutSeconds);
        if (body && isNonEmptyJsonArray(*body)) {
            writeCache(cachePath, *body);
        } else {
            body = readValidCache(cachePath, 0); // fallback to stale valid cache on transient network error
        }

        geode::queueInMainThread([onDone = std::move(onDone), body = std::move(body)]() {
            if (onDone) onDone(std::move(body));
        });
    }).detach();
}

void ApiService::fetchPagedArray(const std::string& baseUrl,
                                 int pageSize,
                                 int maxPages,
                                 const Options& opts,
                                 std::function<void(std::optional<std::string>)> onDone) {
    auto cachePath = Mod::get()->getSaveDir() / opts.cacheKey;

    if (!opts.forceRefresh) {
        if (auto cached = readValidCache(cachePath, opts.cacheTtlSeconds)) {
            if (onDone) onDone(std::move(*cached));
            return;
        }
    }

    std::thread([this, baseUrl, pageSize, maxPages, cachePath, opts, onDone = std::move(onDone)]() {
        std::vector<matjson::Value> combined;
        int after = 0;

        for (int page = 0; page < maxPages; ++page) {
            std::string sep = (baseUrl.find('?') == std::string::npos) ? "?" : "&";
            std::string pageUrl = fmt::format("{}{}limit={}&after={}", baseUrl, sep, pageSize, after);

            auto body = performGetSync(pageUrl, opts.timeoutSeconds);
            if (!body) break;

            auto parsed = matjson::parse(*body);
            if (!parsed.isOk()) break;

            auto val = parsed.unwrap();
            auto arrRes = val.asArray();
            if (!arrRes.isOk()) break;

            auto& items = arrRes.unwrap();
            if (items.empty()) break;

            int lastPos = after;
            for (const auto& item : items) {
                combined.push_back(item);
                int pos = item["position"].asInt().unwrapOr(0);
                if (pos > lastPos) lastPos = pos;
            }

            if (static_cast<int>(items.size()) < pageSize || lastPos <= after) {
                break;
            }
            after = lastPos;
        }

        std::optional<std::string> finalStr = std::nullopt;
        if (!combined.empty()) {
            finalStr = matjson::Value(combined).dump(matjson::NO_INDENTATION);
            writeCache(cachePath, *finalStr);
        } else {
            finalStr = readValidCache(cachePath, 0);
        }

        geode::queueInMainThread([onDone = std::move(onDone), finalStr = std::move(finalStr)]() {
            if (onDone) onDone(std::move(finalStr));
        });
    }).detach();
}
