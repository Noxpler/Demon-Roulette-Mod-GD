#pragma once

#include <matjson.hpp>
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct DemonEntry {
    std::string name;
    int levelID = 0;
    int position = 0;
    bool twoPlayer = false;
    std::string source;
};

struct ArchivedRun {
    std::string timestamp;
    std::string outcome;
    std::string source;
    std::string mode;
    std::string range;
    std::string seed;
    int streak = 0;
    int skipsUsed = 0;
    int goalPercent = 100;
    std::vector<std::string> cleared;
};

struct RunState {
    int streak = 0;
    int bestStreak = 0;
    int skipsUsed = 0;
    int currentPercent = 0;
    int requiredPercent = 1;
    bool rouletteFinished = false;
    bool currentRunArchived = false;
    bool stopped = false;
    std::string runSeedText;
    uint64_t runSeedHash = 0;
    uint64_t rollIndex = 0;
    std::vector<std::string> history;
    std::optional<DemonEntry> activeTarget;
};

enum class DemonSource : uint8_t {
    Pointercrate,
    AREDL,
};

enum class ProgressionMode : uint8_t {
    Completion,
    IncrementalPercent,
};

template <>
struct matjson::Serialize<DemonEntry> {
    static geode::Result<DemonEntry> fromJson(const matjson::Value& v) {
        if (!v.isObject()) return geode::Err("expected object");
        int levelID = v["level_id"].as<int>().unwrapOr(0);
        if (levelID <= 0) return geode::Err("invalid level_id");

        DemonEntry e;
        e.name = v["name"].asString().unwrapOr("Unknown");
        e.levelID = levelID;
        e.position = v["position"].as<int>().unwrapOr(0);
        e.twoPlayer = v["two_player"].asBool().unwrapOr(false);
        e.source = v["source"].asString().unwrapOr("AREDL");
        return geode::Ok(std::move(e));
    }

    static matjson::Value toJson(const DemonEntry& e) {
        return matjson::makeObject({
            {"name", e.name},
            {"level_id", e.levelID},
            {"position", e.position},
            {"two_player", e.twoPlayer},
            {"source", e.source}
        });
    }
};

template <>
struct matjson::Serialize<ArchivedRun> {
    static geode::Result<ArchivedRun> fromJson(const matjson::Value& v) {
        if (!v.isObject()) return geode::Err("expected object");

        ArchivedRun r;
        r.timestamp = v["timestamp"].asString().unwrapOr("Unknown");
        r.outcome = v["outcome"].asString().unwrapOr("Stopped");
        r.source = v["source"].asString().unwrapOr("AREDL");
        r.mode = v["mode"].asString().unwrapOr("Completion");
        r.range = v["range"].asString().unwrapOr("All");
        r.seed = v["seed"].asString().unwrapOr("");
        r.streak = std::max(0, v["streak"].as<int>().unwrapOr(0));
        r.skipsUsed = std::max(0, v["skips_used"].as<int>().unwrapOr(0));
        r.goalPercent = std::clamp(v["goal_percent"].as<int>().unwrapOr(100), 1, 100);
        r.cleared = v["cleared"].as<std::vector<std::string>>().unwrapOr(std::vector<std::string>{});
        return geode::Ok(std::move(r));
    }

    static matjson::Value toJson(const ArchivedRun& r) {
        return matjson::makeObject({
            {"timestamp", r.timestamp},
            {"outcome", r.outcome},
            {"source", r.source},
            {"mode", r.mode},
            {"range", r.range},
            {"seed", r.seed},
            {"streak", r.streak},
            {"skips_used", r.skipsUsed},
            {"goal_percent", r.goalPercent},
            {"cleared", r.cleared}
        });
    }
};

template <>
struct matjson::Serialize<RunState> {
    static geode::Result<RunState> fromJson(const matjson::Value& v) {
        if (!v.isObject()) return geode::Err("expected object");

        RunState s;
        s.streak = std::max(0, v["streak"].as<int>().unwrapOr(0));
        s.bestStreak = std::max(s.streak, v["best_streak"].as<int>().unwrapOr(0));
        s.skipsUsed = std::max(0, v["skips_used"].as<int>().unwrapOr(0));
        s.currentPercent = std::clamp(v["current_percent"].as<int>().unwrapOr(0), 0, 100);
        s.requiredPercent = std::clamp(v["required_percent"].as<int>().unwrapOr(1), 1, 100);
        s.rouletteFinished = v["roulette_finished"].asBool().unwrapOr(false);
        s.currentRunArchived = v["current_run_archived"].asBool().unwrapOr(false);
        s.stopped = v["stopped"].asBool().unwrapOr(false);
        s.runSeedText = v["run_seed_text"].asString().unwrapOr("");
        s.runSeedHash = static_cast<uint64_t>(v["run_seed_hash"].as<int64_t>().unwrapOr(0));
        s.rollIndex = static_cast<uint64_t>(std::max<int64_t>(0, v["roll_index"].as<int64_t>().unwrapOr(0)));
        s.history = v["history"].as<std::vector<std::string>>().unwrapOr(std::vector<std::string>{});
        s.activeTarget = v["target"].as<std::optional<DemonEntry>>().unwrapOr(std::nullopt);
        return geode::Ok(std::move(s));
    }

    static matjson::Value toJson(const RunState& s) {
        return matjson::makeObject({
            {"streak", s.streak},
            {"best_streak", s.bestStreak},
            {"skips_used", s.skipsUsed},
            {"current_percent", s.currentPercent},
            {"required_percent", s.requiredPercent},
            {"roulette_finished", s.rouletteFinished},
            {"current_run_archived", s.currentRunArchived},
            {"stopped", s.stopped},
            {"run_seed_text", s.runSeedText},
            {"run_seed_hash", static_cast<int64_t>(s.runSeedHash)},
            {"roll_index", static_cast<int64_t>(s.rollIndex)},
            {"history", s.history},
            {"target", s.activeTarget}
        });
    }
};
