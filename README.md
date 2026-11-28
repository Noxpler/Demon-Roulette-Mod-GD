# Demon Roulette

A Geode v6 mod for Geometry Dash (`2.2091`) that rolls random extreme demons from **AREDL**, tracks your percentage goals and streaks in-game, and opens each level directly from the menu.

## Current Core Features
- Fetches extreme demons from AREDL (`api.aredl.net`) asynchronously with local 1-hour caching (`aredl_cache.json`) and offline fallback.
- Supports **Completion** (`100%`) and **% At A Time** (`1%` up to `100%`) progression with streak and best streak tracking.
- Opens rolled levels directly from the Main Menu or Pause Menu with clean scene handling when exiting `PlayLayer`.
- Tracks Normal Mode runs (`Practice` and `Test` mode ignored), auto-saves active runs, and includes **Save**, **Load Save**, **Stop**, and **Restart** controls.

## Building

Requires CMake 3.21+, C++23, Geode CLI `>= 4.0.0`, and `GEODE_SDK` (`v6.0.0`):

```bash
cmake -B build
cmake --build build --config RelWithDebInfo --target DemonRoulette_PACKAGE
```

- Discord: https://discord.gg/h76pRsuFch
- License: [MIT License](LICENSE)