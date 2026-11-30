#pragma once
#include "RunData.hpp"
#include <matjson.hpp>
#include <matjson/std.hpp>

template <>
struct matjson::Serialize<DemonEntry> {
    static geode::Result<DemonEntry> fromJson(const matjson::Value& v);
    static matjson::Value toJson(const DemonEntry& e);
};

template <>
struct matjson::Serialize<RunState> {
    static geode::Result<RunState> fromJson(const matjson::Value& v);
    static matjson::Value toJson(const RunState& r);
};

template <>
struct matjson::Serialize<ClearedDemon> {
    static geode::Result<ClearedDemon> fromJson(const matjson::Value& v);
    static matjson::Value toJson(const ClearedDemon& c);
};

template <>
struct matjson::Serialize<ArchivedRun> {
    static geode::Result<ArchivedRun> fromJson(const matjson::Value& v);
    static matjson::Value toJson(const ArchivedRun& a);
};