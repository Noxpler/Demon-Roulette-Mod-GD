# v1.1.0
- Added Android (`android32` & `android64`) and iOS support.
- Added `% At A Time` progression mode (`1%` on demon 1, `2%` on demon 2, up to `100%`) alongside `Completion` mode.
- Added `Include 2-Player Levels` setting toggle.
- Auto-save roulette runs after every new percentage and goal completion.
- Replace previous level scenes when rolling into a new demon so exiting returns cleanly without stepping through previous levels.
- Improved cheat detection using Eclipse and MegaHack Safe Mode APIs alongside Noclip, StartPos, and scheduler speedhack checks.
- Fixed in-level `PlayLayer` exit/transition conflicts when rolling while already inside a level, and updated the Next/Start button prompt after completing a goal.
- Updated mod logo styling.

# v1.0.0
- Initial release with AREDL and Pointercrate demon roulette, customizable rank ranges, animated wheel popup, streak tracking, and manual Save/Load run support.
