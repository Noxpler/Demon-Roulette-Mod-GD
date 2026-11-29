#pragma once
#include <matjson.hpp>
#include <functional>
#include <optional>
#include <string>

class DemonApi {
    public:
        static DemonApi* get();
        void fetchJson(const std::string& url, const std::string& cacheFile, bool forceRefresh, std::function<void(std::optional<matjson::Value>)> callback);

        void fetchPagedJson(
            const std::string& baseUrl,
            int pageSize,
            int maxPages,
            const std::string& cacheFile,
            bool forceRefresh,
            std::function<void(std::optional<matjson::Value>)> callback
        );
};