# v1.5.0
- Upgraded roulette wheel cards with  **level thumbnails** (via Level Thumbnails).
- Added **creator names** on level cards (from Pointercrate and locally cached GD levels).
- Added color-coded **rank badges** (Main List gold, Extended List purple, Legacy slate (blue-gray)) and `[2P]` tags for 2-player demons.

# v1.4.15
- Removed Demon Roulette and Quick Next Buttons from the editor pause menu.

# v1.4.13
- Added **3 Save Slots** so you can save, overwrite, load, and delete multiple runs.
- Added per-slot summaries showing the run's source, streak, target rank, and current progress.
- Any existing manual save was placed into **Slot 1**.

# v1.4.12
- Added a **Next Demon** keybind setting (`keybind-next-demon`) to advance to the next demon directly from the pause menu.
- Locked **Source** and **Progression Mode** per active run so changing settings mid-run won't break or alter the current roulette.
- Updated the popup top bar to display the active run's source and mode (with a `[Locked]` indicator when settings differ) and included them in run summaries and history.

# v1.4.11 (v1.4.10)
- Added 1-Click Seed Controls & QoL: `Quick Copy/Paste/Random Seed buttons` in the popup (top right button, next to the history button), `un-downloaded level indicator`, and `optional keybinds`.

# v1.4.9
- `Detailed Run Archive & Stats`: Show full cleared level history for archived runs, seed, skips, attempts, and duration.

# v1.4.8
- Added option to `show level info (rank + name)` in the ingame goal level hud.

# v1.4.7
- Fixed `Goal HUD appearing in non rolled levels`.

# v1.4.6
- Added Quick Spin Next Button: added a `next demon` button in the `pause menu`.
- Added `Instant Spin` setting.
- Fixed LevelInfoLayer stacking up.

# v1.4.5
- Added Skip Budget & Skips Used Label: use a configurable `skip limit` per run and `track skips used in stats`.
- Custom % At A Time Rules: add `configurable starting %` and `% step size per demon`.
- Goal Reached HUD `SFX + Color` upon reaching your target %.

# v1.4.4
- Added `No-Repeat Run Pool` setting (if levels can repeat in runs).

# v1.4.3
- Bumped version

# v1.4.2
- Fixed Cross-Platform (OS) not getting levels although on the same seed.
- Added `Instant Compelte` to the roulettes cheat detector.

# v1.4.1

# v1.4.0 - REWRITE!!
- FULLY rewritten the code from scratch.
- This means bigger optimization, performance + backend optimization too.
- Updated for **Geode `v6.0.0`** and **Geometry Dash `2.2091`** (`asp::fs` file handling, `geode::Popup` updates, and 5-platform Docker CI builds).
- Split the codebase into clean, focused modules (`DemonApi`, `LevelOpener`, `RouletteManager`, `RunData`, `RunSave`, `RollingLayer`, and `RoulettePopup`).
- Replaced raw threads with `geode::async::runtime().spawnBlocking` + `queueInMainThread`, shared 1-hour local JSON caching with offline fallback for both AREDL and paginated Pointercrate fetches.
- Optimized wheel and HUD performance: lists sort once on download instead of every spin, `RollingLayer::update` only schedules while spinning, and the in-level Goal HUD caches state so it doesn't rebuild text or layout every frame.
- Added `matjson::Serialize` persistence for active runs, manual Save/Load snapshots, deterministic `Run Seed` rolls, live `SettingChangedEventV3` updates, pause-safe FMOD wheel SFX + neighbor card memory, Run History + 25-run Archive (`MDPopup`) with Copy Stats, and `Priority::First` fair-play checks.

# v1.3.0
- Split networking, level navigation, run models, and save serialization into separate modules (`DemonApi`, `LevelOpener`, `RunData`, `RunSave`).
- Replaced raw `std::thread` downloads with Geode `async::runtime().spawnBlocking` and shared cache helpers.
- Switched settings refresh tracking to `SettingChangedEventV3` with `ListenerHandle`, and simplified save storage to `matjson::Serialize` with automatic migration from older saves.
- Optimized wheel spinning by sorting lists once on download, picking random entries by pointer without full-list copies, generating only the wheel cards needed for display, and scheduling `RollingLayer::update` only during spins.
- Replaced legacy Cocos macros and `CCCallFunc` navigation wrappers with modern initializers, `CallFuncExt`, and `CCScheduler` transition handling.

# v1.2.0
- Added Run History viewer, Finished Run Archive, and End-of-Run Summary popup with Copy Stats support.
- Added Seeded Runs (`Run Seed` setting + auto-generated shareable seeds) for deterministic demon order across devices.
- Added toggleable In-Level Goal HUD setting (`Goal % | Streak`) with configurable HUD Corner and HUD Scale.
- Added wheel tick and landing sound effects (with toggle in Settings).
- Added Strict Mode (locks rerolls once a demon is rolled) and a Skips Used counter.
- Added Rank Range Presets (`All Levels`, `Main List`, `Extended List`, `Top 150`, `Legacy`) and a `Use Custom Rank Range` toggle that locks Min/Max inputs when inactive.
- Added Unbeaten Levels Only filter to skip demons you already have 100% normal completion on.
- Added macOS support alongside Windows, Android, and iOS.
- Fixed false cheat detections on instant respawn, dual deaths, Safe Mode completions, and level resets, and fixed Custom Rank settings parsing in `mod.json`.

# v1.1.0
- Added Android (`android32` & `android64`) and iOS support.
- Added `% At A Time` progression mode (`1%` on demon 1, `2%` on demon 2, up to `100%`) alongside `Completion` mode.
- Added `Include 2-Player Levels` setting toggle.
- Auto-save roulette runs after every new percentage and goal completion.
- Replace previous level scenes when rolling into a new demon so exiting returns cleanly without stepping through previous levels.
- Added fair-play checks ignoring Practice Mode, Test Mode, StartPos attempts, noclip deaths, and scheduler speedhacks.
- Fixed in-level `PlayLayer` exit/transition conflicts when rolling while already inside a level, and updated the Next/Start button prompt after completing a goal.
- Polished rolling cards to remove extra divider lines and keep real neighbor cards after landing.
- Updated mod logo styling.

# v1.0.0
- Initial release with AREDL and Pointercrate demon roulette, customizable rank ranges, animated wheel popup, streak tracking, and manual Save/Load run support.