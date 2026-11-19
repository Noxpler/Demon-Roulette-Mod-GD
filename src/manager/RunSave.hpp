#pragma once

#include "RunData.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace run_save {

uint64_t hashSeed(std::string_view text);
uint64_t mix64(uint64_t x);
std::string makeSeed();
std::string nowString();

void saveState(const RunState& state);
RunState loadState(const std::string& defaultSource);

bool saveSlot(const RunState& state, const std::string& modeName, const std::string& sourceName);
bool hasSlot();
std::optional<RunState> loadSlot(int bestStreak, std::string& outMode, std::string& outSource);

std::vector<ArchivedRun> loadArchive();
void saveArchive(const std::vector<ArchivedRun>& archive);

std::string summaryMarkdown(const RunState& state,
                            const std::vector<ArchivedRun>& archive,
                            const std::string& sourceName,
                            const std::string& rangeText,
                            const std::string& modeName,
                            int goalPercent);

std::string summaryText(const RunState& state,
                        const std::string& sourceName,
                        const std::string& rangeText,
                        const std::string& modeName,
                        int goalPercent);

}
