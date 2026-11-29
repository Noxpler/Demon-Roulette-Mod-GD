#include "RunSave.hpp"
#include <algorithm>

geode::Result<DemonEntry> matjson::Serialize<DemonEntry>::fromJson(const matjson::Value& v) {
    if (!v.isObject()) return geode::Err("expected object");

    DemonEntry e;
    e.name = v["name"].asString().unwrapOr("Unknown");
    e.levelID = v["level_id"].as<int>().unwrapOr(0);
    e.position = v["position"].as<int>().unwrapOr(0);
    e.twoPlayer = v["two_player"].as<bool>().unwrapOr(false);
    e.source = v["source"].asString().unwrapOr("AREDL");
    return geode::Ok(std::move(e));
}

matjson::Value matjson::Serialize<DemonEntry>::toJson(const DemonEntry& e) {
    return matjson::makeObject({
        {"name", e.name},
        {"level_id", e.levelID},
        {"position", e.position},
        {"two_player", e.twoPlayer},
        {"source", e.source}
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
        {"roll_index", r.rollIndex}
    });
}