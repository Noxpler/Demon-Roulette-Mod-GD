#pragma once

#include <Geode/Geode.hpp>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

class DemonApi {
public:
    static DemonApi* get();

    void fetch(const std::string& url,
               const std::string& cacheKey,
               bool forceRefresh,
               std::function<void(std::optional<std::string>)> onDone);

    void fetchPaged(const std::string& baseUrl,
                    int pageSize,
                    int maxPages,
                    const std::string& cacheKey,
                    bool forceRefresh,
                    std::function<void(std::optional<std::string>)> onDone);

private:
    DemonApi() = default;
    ~DemonApi() = default;
};
