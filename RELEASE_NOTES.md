# Road Rash 64 Recompiled 1.5.2

- Fixed a crash when selecting Big Game Co-op during an active online session. Offline A and Start still open co-op normally. This addresses a reproduced path to the failure in [#51](https://github.com/linkssy2/RoadRash64Recompiled/issues/51).
- The game now rejects invalid mode changes before leaving the current screen. If a loading destination is invalid, it can recover to the main menu.
- Added Apple Silicon build support from [ClickClick5's PR #47](https://github.com/linkssy2/RoadRash64Recompiled/pull/47), including an optional MK64 importer. The source package includes the macOS build guide. No Mac binary is included.

Use the **Win64** ZIP on Windows x64 or the **Linux-Experimental** ZIP on Linux x64. The source ZIP is for compiling the game. Existing Extreme Traffic settings and network protocol 72 are unchanged.

Supply your own Road Rash 64 USA v1.0 ROM. Optional MK64 conversion requires your own supported Mario Kart 64 USA ROM. The downloads exclude ROMs, converted courses and save files.
