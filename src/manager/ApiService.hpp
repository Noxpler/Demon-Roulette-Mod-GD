#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

class ApiService {
public:
    struct Options {
        std::string cacheKey;
        int timeoutSeconds = 15;
        int cacheTtlSeconds = 3600;
        bool forceRefresh = false;
    };

    static ApiService* get();

    void fetchRaw(const std::string& url,
                  const Options& opts,
                  std::function<void(std::optional<std::string>)> onDone);

    void fetchPagedArray(const std::string& baseUrl,
                         int pageSize,
                         int maxPages,
                         const Options& opts,
                         std::function<void(std::optional<std::string>)> onDone);

private:
    ApiService();
    ~ApiService();

    std::optional<std::string> readValidCache(const std::filesystem::path& path, int ttlSeconds) const;
    void writeCache(const std::filesystem::path& path, const std::string& body) const;
    std::optional<std::string> performGetSync(const std::string& url, int timeoutSeconds) const;
};
