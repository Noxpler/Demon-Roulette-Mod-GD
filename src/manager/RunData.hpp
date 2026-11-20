#pragma once
#include <string>

struct DemonEntry {
    std::string name;
    int levelID = 0;
    int position = 0;
    bool twoPlayer = false;
    std::string source;
};