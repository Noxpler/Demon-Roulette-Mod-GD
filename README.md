# Demon Roulette

A cross-platform [Geode](https://geode-sdk.org/) mod for **Geometry Dash (2.2081)** that lets you spin an animated roulette wheel for random extreme demons from **AREDL** or **Pointercrate**, track your streak live in-game, and jump straight into each level.

## Features

- **Two Demon Lists:** Pulls ranked demons from **AREDL** (`api.aredl.net`) or **Pointercrate** (`pointercrate.com/api/v2`) with local caching and one-click refresh.
- **Two Progression Modes:**
  - **Completion:** Beat each rolled demon (`100%`) to build your streak.
  - **`% At A Time`:** Classic Demon Roulette rules — reach `1%` on your first demon, `2%` on your second, and continue up to `100%`.
- **Seeded Runs:** Enter a custom **Run Seed** in settings (or copy your auto-generated seed from Run History / Copy Stats) so players on any platform roll the exact same sequence of demons.
- **Rank Presets & Filters:** Choose from **All Levels**, **Main List (`#1-75`)**, **Extended List (`#76-150`)**, **Top 150 (`#1-150`)**, **Legacy (`#151+`)**, or enable **Use Custom Rank Range** for manual Min/Max bounds, plus **Include 2-Player Levels** and **Unbeaten Levels Only** toggles.
- **In-Level Goal HUD:** Displays `Goal: X% | Streak: Y` while playing, with **HUD Corner** (`Top-Left`, `Top-Right`, `Bottom-Left`, `Bottom-Right`) and **HUD Scale** settings.
- **Wheel Sound Effects:** Crisp tick and landing SFX during wheel spins (toggleable in settings).
- **Run History, Archive & Summary:** View your active streak, cleared demons, seed, and **Finished Run Archive**, and copy formatted stats to your clipboard with **Copy Stats**.
- **Strict Mode & Skips Counter:** Optionally lock rerolls once a demon is rolled, or track total skips used in the run.
- **Auto-Save & Scene Replacement:** Saves run progress automatically after every new percentage and goal clear, supports manual **Save / Load / Stop / Restart**, and cleanly replaces previous level screens when jumping to a newly rolled demon.
- **Fair Play Checks:** Ignores Practice Mode, Test Mode, StartPos runs, Noclip, Speedhack, and active cheats reported by **Eclipse** and **MegaHack**.

## Platforms

- Windows (`win`)
- macOS (`mac`)
- Android (`android32` & `android64`)
- iOS (`ios`)

## Building

Requires CMake `>= 3.21`, a C++23 compiler, and `GEODE_SDK` configured:

```bash
cmake -B build
cmake --build build --config RelWithDebInfo --target DemonRoulette_PACKAGE
```

## Links & License

- **Discord:** https://discord.gg/h76pRsuFch
- **License:** [MIT License](LICENSE)
