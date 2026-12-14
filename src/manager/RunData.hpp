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
    std::string creator;
};

struct ClearedDemon {
    std::string name;
    int levelID = 0;
    int position = 0;
    int goalPercent = 100;
    int attempts = 0;
    int durationSec = 0;
    std::string creator;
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
    int currentAttempts = 0;
    int currentDurationSec = 0;
    int totalAttempts = 0;
    int totalDurationSec = 0;
    std::vector<ClearedDemon> history;
    std::string source;
    std::string mode;
};

struct ArchivedRun {
    std::string timestamp;
    std::string source;
    std::string mode;
    std::string seed;
    int streak = 0;
    bool finished = false;
    int skipsUsed = 0;
    int totalAttempts = 0;
    int totalDurationSec = 0;
    std::vector<ClearedDemon> history;
};