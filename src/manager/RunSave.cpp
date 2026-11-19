#include "RunSave.hpp"

#include <Geode/loader/Mod.hpp>
#include <Geode/utils/general.hpp>

#include <ctime>
#include <random>

using namespace geode::prelude;

namespace {

uint64_t fixSeedHash(uint64_t savedHash, std::string_view seedText) {
    if (savedHash != 0) return savedHash;
    return seedText.empty() ? 0 : run_save::hashSeed(seedText);
}

RunState loadOldSave(Mod* mod, const std::string& defaultSource) {
    RunState state;
    state.streak = mod->getSavedValue<int>("streak", 0);
    state.bestStreak = std::max(state.streak, mod->getSavedValue<int>("best_streak", 0));
    state.skipsUsed = std::max(0, mod->getSavedValue<int>("skips_used", 0));
    state.currentPercent = mod->getSavedValue<int>("current_percent", 0);
    state.requiredPercent = std::clamp(mod->getSavedValue<int>("required_percent", 1), 1, 100);
    state.rouletteFinished = mod->getSavedValue<bool>("roulette_finished", false);
    state.currentRunArchived = mod->getSavedValue<bool>("current_run_archived", false);
    state.stopped = mod->getSavedValue<bool>("stopped", false);
    state.runSeedText = mod->getSavedValue<std::string>("run_seed_text", "");
    state.runSeedHash = fixSeedHash(static_cast<uint64_t>(mod->getSavedValue<int64_t>("run_seed_hash", 0)), state.runSeedText);
    state.rollIndex = static_cast<uint64_t>(std::max<int64_t>(0, mod->getSavedValue<int64_t>("roll_index", 0)));
    state.history = mod->getSavedValue<std::vector<std::string>>("history", {});

    auto targetVal = mod->getSavedValue<matjson::Value>("active_target", matjson::Value(nullptr));
    state.activeTarget = targetVal.as<std::optional<DemonEntry>>().unwrapOr(std::nullopt);
    if (!state.activeTarget) {
        int oldID = mod->getSavedValue<int>("target_level_id", 0);
        if (oldID > 0) {
            state.activeTarget = DemonEntry{
                fmt::format("Level {}", oldID), oldID, 0, false, defaultSource
            };
        }
    }
    return state;
}

}

namespace run_save {

uint64_t hashSeed(std::string_view text) {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : text) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    return hash == 0 ? 1ULL : hash;
}

uint64_t mix64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

std::string makeSeed() {
    static std::mt19937 rng(std::random_device{}());
    uint32_t raw = rng();
    if (raw == 0) raw = 1;
    return fmt::format("{:08X}", raw);
}

std::string nowString() {
    std::tm tmBuf = geode::localtime(std::time(nullptr));
    char buf[32]{};
    if (std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmBuf) > 0) {
        return std::string(buf);
    }
    return "Unknown";
}

void saveState(const RunState& state) {
    auto* mod = Mod::get();
    mod->setSavedValue("active_run", state);
    mod->setSavedValue("best_streak", state.bestStreak);
}

RunState loadState(const std::string& defaultSource) {
    auto* mod = Mod::get();
    if (mod->hasSavedValue("active_run")) {
        auto state = mod->getSavedValue<RunState>("active_run", RunState{});
        state.bestStreak = std::max(state.bestStreak, mod->getSavedValue<int>("best_streak", 0));
        state.runSeedHash = fixSeedHash(state.runSeedHash, state.runSeedText);
        return state;
    }
    return loadOldSave(mod, defaultSource);
}

bool saveSlot(const RunState& state, const std::string& modeName, const std::string& sourceName) {
    matjson::Value saved = state;
    saved["progression_mode"] = modeName;
    saved["source"] = sourceName;
    Mod::get()->setSavedValue("saved_run", saved);
    saveState(state);
    return true;
}

bool hasSlot() {
    auto saved = Mod::get()->getSavedValue<matjson::Value>("saved_run", matjson::Value(nullptr));
    if (!saved.isObject()) return false;
    return saved["target"].isObject() || saved["streak"].as<int>().unwrapOr(0) > 0;
}

std::optional<RunState> loadSlot(int bestStreak, std::string& outMode, std::string& outSource) {
    if (!hasSlot()) return std::nullopt;
    auto saved = Mod::get()->getSavedValue<matjson::Value>("saved_run", matjson::Value(nullptr));
    auto parsed = saved.as<RunState>().ok();
    if (!parsed) return std::nullopt;

    RunState state = std::move(*parsed);
    state.bestStreak = std::max(bestStreak, state.streak);
    state.currentRunArchived = state.rouletteFinished;
    state.runSeedHash = fixSeedHash(state.runSeedHash, state.runSeedText);
    state.stopped = !state.activeTarget.has_value() && !state.rouletteFinished;

    outMode = saved["progression_mode"].asString().unwrapOr("");
    outSource = saved["source"].asString().unwrapOr("");
    return state;
}

std::vector<ArchivedRun> loadArchive() {
    return Mod::get()->getSavedValue<std::vector<ArchivedRun>>("run_archive", {});
}

void saveArchive(const std::vector<ArchivedRun>& archive) {
    Mod::get()->setSavedValue("run_archive", archive);
}

std::string summaryMarkdown(const RunState& state,
                            const std::vector<ArchivedRun>& archive,
                            const std::string& sourceName,
                            const std::string& rangeText,
                            const std::string& modeName,
                            int goalPercent) {
    std::string seedLine = state.runSeedText.empty() ? "Auto" : state.runSeedText;
    std::string out = fmt::format(
        "**List:** {} ({})\n"
        "**Mode:** {} | **Seed:** `{}`\n"
        "**Streak:** {} (Best: {})\n"
        "**Goal:** {}% | **Skips Used:** {}\n",
        sourceName, rangeText, modeName, seedLine, state.streak, state.bestStreak, goalPercent, state.skipsUsed
    );

    if (state.activeTarget) {
        out += fmt::format("**Current Target:** #{} {} ({}%)\n", state.activeTarget->position, state.activeTarget->name, state.currentPercent);
    }

    out += "\n### Cleared Demons\n";
    if (state.history.empty()) {
        out += "- *No demons cleared yet.*\n";
    } else {
        for (size_t i = 0; i < state.history.size(); ++i) {
            out += fmt::format("{}. {}\n", i + 1, state.history[i]);
        }
    }

    out += "\n### Finished Run Archive\n";
    if (archive.empty()) {
        out += "- *No past runs archived yet.*\n";
    } else {
        for (size_t i = 0; i < archive.size(); ++i) {
            const auto& r = archive[i];
            std::string rSeed = r.seed.empty() ? "-" : r.seed;
            out += fmt::format(
                "{}. **[{}]** {} | {} ({}) | Streak **{}**, Skips {}, Goal {}% | Seed `{}` ({})\n",
                i + 1, r.outcome, r.source, r.mode, r.range, r.streak, r.skipsUsed, r.goalPercent, rSeed, r.timestamp
            );
        }
    }
    return out;
}

std::string summaryText(const RunState& state,
                        const std::string& sourceName,
                        const std::string& rangeText,
                        const std::string& modeName,
                        int goalPercent) {
    std::string seedLine = state.runSeedText.empty() ? "Auto" : state.runSeedText;
    std::string out = fmt::format(
        "Demon Roulette ({} | {} | {} | Seed: {})\n"
        "Streak: {} (Best: {}) | Goal: {}% | Skips: {}\n",
        sourceName, rangeText, modeName, seedLine, state.streak, state.bestStreak, goalPercent, state.skipsUsed
    );
    if (!state.history.empty()) {
        out += "Cleared:\n";
        for (size_t i = 0; i < state.history.size(); ++i) {
            out += fmt::format("{}. {}\n", i + 1, state.history[i]);
        }
    }
    return out;
}

}
