#pragma once
#include <matjson.hpp>
#include <functional>
#include <optional>
#include <string>

class DemonApi {
    public:
        static DemonApi* get();
        void fetchJson(const std::string& url, std::function<void(std::optional<matjson::Value>)> callback);
};