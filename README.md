# Demon Roulette

A Geode mod for Geometry Dash (2.2081) that rolls random extreme demons from **AREDL** or **Pointercrate**, tracks your percentage goals and streaks in-game, and opens each level directly from the menu.

## Features
- Pulls extreme demon lists from AREDL (`api.aredl.net`) or Pointercrate (`pointercrate.com/api/v2`) with local caching.
- Play either **Completion** mode or classic **% At A Time** roulette (1% up to 100%).
- Shareable **Run Seed** support for deterministic rolls across platforms.
- Rank range presets (`All Levels`, `Main List`, `Extended List`, `Top 150`, `Legacy`) or custom min/max bounds, plus 2-player and unbeaten-only filters.
- Configurable in-level Goal HUD (corner and scale) and wheel spin/landing SFX.
- Run History, Finished Run Archive, Copy Stats, Strict Mode, and manual Save/Load/Stop/Restart controls.
- Ignores Practice Mode, Test Mode, StartPos attempts, speedhack, and noclip.

## Building

Requires CMake 3.21+, C++23, and `GEODE_SDK`:

```bash
cmake -B build
cmake --build build --config RelWithDebInfo --target DemonRoulette_PACKAGE
```

- Discord: https://discord.gg/h76pRsuFch
- License: [MIT License](LICENSE)
