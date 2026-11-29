#pragma once
#include <string>
#include <optional>

struct DemonEntry {
    std::string name;
    int levelID = 0;
    int position = 0;
    bool twoPlayer = false;
    std::string source;
};

struct RunState {
    std::optional<DemonEntry> activeTarget;
    int streak = 0;
    int bestStreak = 0;
    int currentPercent = 0;
    int requiredPercent = 1;
    bool rouletteFinished = false;
    std::string runSeed;
    int rollIndex = 0;
};