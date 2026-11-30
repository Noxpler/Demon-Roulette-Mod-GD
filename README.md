# Demon Roulette

A Geode mod that rolls random demons from **AREDL** and **Pointercrate**, tracks your
goals and streaks in game, and opens each level automatically (setting, default its on) or directly from the menu.

## Main Features
- Fetches demons from **AREDL** (`api.aredl.net`) and **Pointercrate** (`pointercrate.com/api/v2`)
with 1 hour caching (`aredl_cache.json`) / (`pointercrate_cache.json`) for fallbacks (such as being offline).
- 2 Progression Modes **Completion** (`100%`) and **% At A Time** (`1%, 2% up to 100`) with streak + best streak tracking and saving.
- Open levels directly from the menu.
- **Seeded runs** so you can play on the same set and order of levels as your friends.
- **Cheat Detection** (Practice mode, startpos, speedhack and noclip), and **automatic saving**.

## Building
Supports cross platform building (`windows, mac, ios and android`) are all built using the new Docker (`geode-sdk/build-geode-mod-docker`) via github actions (`.github.workflows/build.yml`) You can download the combined (`.geode`) file from the **merge** button in the **actions** tab.

## Local Building
Requires CMake `3.21+`, `C++23`, Geode CLI (`4.0.0+`), and Geode SDK (`v6.0.0`)

```bash
cmake -B build
cmake --build build --config RelWithDebInfo
```