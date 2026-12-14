#include "RunSave.hpp"
#include <algorithm>

namespace {
    matjson::Value historyToJson(const std::vector<ClearedDemon>& history) {
        std::vector<matjson::Value> arr;
        arr.reserve(history.size());
        for (const auto& entry : history) {
            arr.push_back(matjson::Serialize<ClearedDemon>::toJson(entry));
        }
        return matjson::Value(std::move(arr));
    }
}

geode::Result<DemonEntry> matjson::Serialize<DemonEntry>::fromJson(const matjson::Value& v) {
    if (!v.isObject()) return geode::Err("expected object");

    DemonEntry e;
    e.name = v["name"].asString().unwrapOr("Unknown");
    e.levelID = v["level_id"].as<int>().unwrapOr(0);
    e.position = v["position"].as<int>().unwrapOr(0);
    e.twoPlayer = v["two_player"].as<bool>().unwrapOr(false);
    e.source = v["source"].asString().unwrapOr("AREDL");
    e.creator = v["creator"].asString().unwrapOr("");
    return geode::Ok(std::move(e));
}

matjson::Value matjson::Serialize<DemonEntry>::toJson(const DemonEntry& e) {
    return matjson::makeObject({
        {"name", e.name},
        {"level_id", e.levelID},
        {"position", e.position},
        {"two_player", e.twoPlayer},
        {"source", e.source},
        {"creator", e.creator}
    });
}

geode::Result<RunState> matjson::Serialize<RunState>::fromJson(const matjson::Value& v) {
    if (!v.isObject()) return geode::Err("expected object");

    RunState r;
    if (v["active_target"].isObject()) {
        auto target = matjson::Serialize<DemonEntry>::fromJson(v["active_target"]);
        if (target.isOk()) r.activeTarget = std::move(target).unwrap();
    }

    r.streak = std::max(0, v["streak"].as<int>().unwrapOr(0));
    r.bestStreak = std::max(r.streak, v["best_streak"].as<int>().unwrapOr(0));
    r.currentPercent = std::clamp(v["current_percent"].as<int>().unwrapOr(0), 0, 100);
    r.requiredPercent = std::clamp(v["required_percent"].as<int>().unwrapOr(1), 1, 100);
    r.rouletteFinished = v["roulette_finished"].as<bool>().unwrapOr(false);
    r.runSeed = v["run_seed"].asString().unwrapOr("");
    r.rollIndex = std::max(0, v["roll_index"].as<int>().unwrapOr(0));
    r.skipsUsed = std::max(0, v["skips_used"].as<int>().unwrapOr(0));
    r.currentAttempts = std::max(0, v["current_attempts"].as<int>().unwrapOr(0));
    r.currentDurationSec = std::max(0, v["current_duration_sec"].as<int>().unwrapOr(0));
    r.totalAttempts = std::max(0, v["total_attempts"].as<int>().unwrapOr(0));
    r.totalDurationSec = std::max(0, v["total_duration_sec"].as<int>().unwrapOr(0));
    r.source = v["source"].asString().unwrapOr("");
    r.mode = v["mode"].asString().unwrapOr("");

    if (auto arr = v["history"].asArray(); arr.isOk()) {
        for (const auto& item : arr.unwrap()) {
            if (auto entry = matjson::Serialize<ClearedDemon>::fromJson(item); entry.isOk()) {
                r.history.push_back(std::move(entry).unwrap());
            }
        }
    }

    return geode::Ok(std::move(r));
}

matjson::Value matjson::Serialize<RunState>::toJson(const RunState& r) {
    matjson::Value target = r.activeTarget

    ? matjson::Serialize<DemonEntry>::toJson(*r.activeTarget)
    : matjson::Value(nullptr);

    return matjson::makeObject({
        {"active_target", target},
        {"streak", r.streak},
        {"best_streak", r.bestStreak},
        {"current_percent", r.currentPercent},
        {"required_percent", r.requiredPercent},
        {"roulette_finished", r.rouletteFinished},
        {"run_seed", r.runSeed},
        {"roll_index", r.rollIndex},
        {"skips_used", r.skipsUsed},
        {"current_attempts", r.currentAttempts},
        {"current_duration_sec", r.currentDurationSec},
        {"total_attempts", r.totalAttempts},
        {"total_duration_sec", r.totalDurationSec},
        {"history", historyToJson(r.history)},
        {"source", r.source},
        {"mode", r.mode}
    });
}

geode::Result<ClearedDemon> matjson::Serialize<ClearedDemon>::fromJson(const matjson::Value& v) {
    if (!v.isObject()) return geode::Err("expected object");
    ClearedDemon c;
    c.name = v["name"].asString().unwrapOr("Unknown");
    c.levelID = v["level_id"].as<int>().unwrapOr(0);
    c.position = v["position"].as<int>().unwrapOr(0);
    c.goalPercent = std::clamp(v["goal_percent"].as<int>().unwrapOr(100), 1, 100);
    c.attempts = std::max(0, v["attempts"].as<int>().unwrapOr(0));
    c.durationSec = std::max(0, v["duration_sec"].as<int>().unwrapOr(0));
    c.creator = v["creator"].asString().unwrapOr("");
    return geode::Ok(std::move(c));
}

matjson::Value matjson::Serialize<ClearedDemon>::toJson(const ClearedDemon& c) {
    return matjson::makeObject({
        {"name", c.name},
        {"level_id", c.levelID},
        {"position", c.position},
        {"goal_percent", c.goalPercent},
        {"attempts", c.attempts},
        {"duration_sec", c.durationSec},
        {"creator", c.creator}
    });
}

geode::Result<ArchivedRun> matjson::Serialize<ArchivedRun>::fromJson(const matjson::Value& v) {
    if (!v.isObject()) return geode::Err("expected object");

    ArchivedRun a;
    a.timestamp = v["timestamp"].asString().unwrapOr("");
    a.source = v["source"].asString().unwrapOr("AREDL");
    a.mode = v["mode"].asString().unwrapOr("Completion");
    a.streak = std::max(0, v["streak"].as<int>().unwrapOr(0));
    a.finished = v["finished"].as<bool>().unwrapOr(false);
    a.seed = v["seed"].asString().unwrapOr("");
    a.totalAttempts = std::max(0, v["total_attempts"].as<int>().unwrapOr(0));
    a.totalDurationSec = std::max(0, v["total_duration_sec"].as<int>().unwrapOr(0));

    if (auto arr = v["history"].asArray(); arr.isOk()) {
        for (const auto& item : arr.unwrap()) {
            if (auto entry = matjson::Serialize<ClearedDemon>::fromJson(item); entry.isOk()) {
                a.history.push_back(std::move(entry).unwrap());
            }
        }
    }
    
    return geode::Ok(std::move(a));
}

matjson::Value matjson::Serialize<ArchivedRun>::toJson(const ArchivedRun& a) {
    return matjson::makeObject({
        {"timestamp", a.timestamp},
        {"source", a.source},
        {"mode", a.mode},
        {"streak", a.streak},
        {"finished", a.finished},
        {"history", historyToJson(a.history)},
        {"skips_used", a.skipsUsed},
        {"seed", a.seed},
        {"total_attempts", a.totalAttempts},
        {"total_duration_sec", a.totalDurationSec}
    });
}