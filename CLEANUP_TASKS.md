# Refactor cleanup

Check off each task after focused testing. Add a short note under it with the result or any blocker.

- [x] **1. Require renderer verification coverage.** For Spear Pillar and Geonet with `--verify-renderer`, require positive decoder, display-list and texture comparison counts and zero mismatches.
  - The host suite passed, including verdict tests for missing coverage, zero counts and mismatches. Both archived [Q6 replay logs](REVIEW_PROGRESS.md#closeout--2026-12-28) passed the new verdict. PPSSPP was not rerun for this verdict-only change.

- [x] **2. Skip unnecessary SoulSilver rebuilds.** Skip the default replay build when no selected scenario needs it. Give the Python-built objects a dependency on their own compiler command.
  - Geonet and Mahogany ice room passed in a targeted run that skipped the default build. A warp flag change rebuilt the diagnostic object without invoking the Python builders. The restored release passed the package audit and linked the normal renderer.

- [x] **3. Confirm warp destinations in replays.** Both diagnostic warp tasks report the current map after the game's warp task finishes. The replay verdict checks that map.
  - The host suite rejected request-only and wrong-map logs. The Mahogany ice room and all four Platinum weather replays passed in PPSSPP.

Keep separate verification builds and PSP-specific optimizations. Leave ROM profiling, GU telemetry and WM test extraction for later. Q3b stays in [REVIEW_PROGRESS.md](REVIEW_PROGRESS.md) as a separate release check.
