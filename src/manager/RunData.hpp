#pragma once
#include <string>
#include <optional>
#include <vector>

struct DemonEntry {
    std::string name;
    int levelID = 0;
    int position = 0;
    bool twoPlayer = false;
    std::string source;
};

struct ClearedDemon {
    std::string name;
    int levelID = 0;
    int position = 0;
    int goalPercent = 100;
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
    int skipsUsed = 0;
    std::vector<ClearedDemon> history;
};

struct ArchivedRun {
    std::string timestamp;
    std::string source;
    std::string mode;
    int streak = 0;
    bool finished = false;
    int skipsUsed = 0;
    std::vector<ClearedDemon> history;
};