inst# Engineering review progress

## How to resume

**Closeout recorded. Release sign-off remains open on Q3b.** The short review stops at Q8a. The original queue remains a reference backlog.

### Working rules

- Aim for 5–10 minutes of active work per task. Start with the current staged, unstaged, deleted and untracked files. Reuse matching evidence and existing fixtures. If a task runs long, record the last successful step and resume that ID.
- Start with a focused host test where possible. Keep each fix independently buildable. Rebuild only affected targets in an isolated working directory. Check staged inputs against the working tree. Reuse objects only with matching dependencies, toolchain and flags. Isolate different configurations and refresh affected targets when unsure.
- After a production change, rerun the affected test and one relevant replay per affected port. Count Q4–Q6 runs when they cover that change. Reopen only checks invalidated by later edits. Reserve fresh release builds for Q7. Avoid full matrices and speculative refactors.
- Preserve local work and existing builds. Use private local ROMs and copied test fixtures only. Archive prior logs before retries. Keep commands, results and input fingerprints under `.work/quality/<task>/`. Never commit private inputs or outputs.
- Check a box only with evidence. Add one session log line with date, revision, local changes, command, result, evidence path and next task. Leave blocked checks open with the exact dependency and continue with independent work. Keep original IDs unchecked unless their full criteria pass.

## Short queue · 8 packages, 16 tasks

### 1 · ROM access
- [x] **Q1a** T03/D06. Reject invalid and closed handles in both ports. Close one and read its sibling. Force SoulSilver handle allocation failure and verify the shared stream remains usable.
- [x] **Q1b** T04. Force optional cache allocation failure. Compare fallback bytes and offsets with the fixture and verify bounded retries and cleanup.

### 2 · Wireless
- [x] **Q2a** T05–06. Use a fake peer and controlled time. Duplicate a packet and drop an acknowledgment. Verify single delivery and bounded retries.
- [x] **Q2b** T07–08. Disconnect mid-trade and restart once. Check terminal callbacks, empty queues and absence of stale events.

### 3 · Renderer safety
- [x] **Q3a** T09–11. Exercise one allocation failure with queued resources. Check bounded fallback, list capacity and no reclamation before the GPU fence.
- [ ] **Q3b** T12–14. Test a truncated final operand and a misaligned valid list under ASan/UBSan. Require bounded rejection and matching valid output. Fix demonstrated unsafe reads locally.
  - Deferred 2026-12-28. Codex repeatedly displayed a cybersecurity block when asked to run this task. Test results are unconfirmed.

### 4 · Platinum gameplay
- [x] **Q4a** PT01/G03. Run one normal Spear Pillar replay. Check bounded completion, portal and blending. Keep the frame and timing log for Q6a.

### 5 · SoulSilver gameplay
- [x] **Q5a** SS16/G10. Run one normal Geonet replay. Check bounded completion, windows and transition. Keep the frame and timing log for Q6b.

### 6 · Graphics and performance
- [x] **Q6a** V01–02. Replay Spear Pillar with renderer verification. Require nonzero coverage, zero mismatches, visual agreement with Q4a and restored release settings.
- [x] **Q6b** V01/V03. Repeat for Geonet against Q5a. Check texture counters and release restoration.
- [x] **Q6c** M06–07 subset. Inspect existing normal replay timings for both games. Record the largest observed slowdown or missing metrics. Separate verification overhead from gameplay. No new profiling infrastructure.

### 7 · Final validation
- [x] **Q7a** L09. Freeze the candidate input manifest. Run whitespace checks, normal host tests and static analysis. Triage new diagnostics.
- [x] **Q7b** Run host ASan/UBSan on the same inputs. Record failures and any sanitizer limitations.
- [x] **Q7c** Platinum only. Reuse K01 procedure on fresh inputs. Check strict renderer compilation, release link, PRX, packaged EBOOT, loader audit, release flags and warning delta.
- [x] **Q7d** SoulSilver only. Repeat Q7c using K05 procedure against the same candidate. Keep SDK and generated warnings separate from project warnings.

### 8 · Closeout
- [x] **Q8a** L08 subset. Summarize passed checks, unresolved findings, deferred coverage and evidence by port. Separate host, emulator and hardware results. Report any remaining release blockers. Stop here.

Close the short review only when all required checks pass. Treat reproducible corruption, unsafe memory access, broken gameplay, failed packaging or loader checks as blockers. Missing optional timing data limits performance claims. Physical PSP testing, live two-peer trade, exhaustive replays, architecture changes and style cleanup stay deferred unless a concrete failure needs them.

## Closeout · 2026-12-28

The candidate is the 1,566-file Q7a snapshot based on `3d378cd`, including the staged, unstaged and untracked build and test inputs. The live inputs, snapshot and clean build copies matched the frozen manifest. [Candidate manifest](.work/quality/Q7a/inputs.sha256)

| Scope | Platinum | SoulSilver |
| --- | --- | --- |
| Host | Shared checks passed for both port configurations. | Shared checks passed for both port configurations. |
| PPSSPP | Spear Pillar passed in normal and renderer-verification runs. The normal run exited at frame 20,000. The portal region matched under verification. [Normal log](.work/quality/Q4a/run01/source/.work/tests/spear-pillar.log) · [Verification checks](.work/quality/Q6a/check.log) | Geonet passed in normal and renderer-verification runs. The globe texture reduced from 1024×512 to 512×256, and the final frame matched under verification. [Normal log](.work/quality/Q5a/run01/tests/geonet.log) · [Verification checks](.work/quality/Q6b/check.log) |
| Clean PSP build and static audit | All 1,023 overlay units compiled. Strict renderer checks, release flags, ELF, PRX, EBOOT and loader audit passed. Warning delta versus K01 was zero. [Package checks](.work/quality/Q7c/clean/package-check.log) · [Warning comparison](.work/quality/Q7c/warning-delta.log) | All 529 game units and the overworld translation compiled. Strict renderer checks, release flags, ELF, PRX, EBOOT and loader audit passed. Warning delta versus K05 was zero. [Package checks](.work/quality/Q7d/release/package-check.log) · [Warning comparison](.work/quality/Q7d/warning-delta.log) |
| Physical PSP | Launch, compatibility and frame timings remain unverified for this candidate. | Launch, compatibility and frame timings remain unverified for this candidate. |

The shared host suite passed 34 normal checks, 34 ASan/UBSan checks with leak detection disabled, and eight GCC analyzer units. Focused host probes covered ROM handle isolation and cache fallback, scripted wireless retries and disconnect recovery, and renderer allocation failure with queued resources. [Normal host](.work/quality/Q7a/host.log) · [ASan/UBSan](.work/quality/Q7b/wrapped-leaks-0.log) · [Analyzer](.work/quality/Q7a/analyze.log)

**Release sign-off remains open.** Completed checks showed no reproducible corruption, unsafe memory access, gameplay failure, or packaging failure. Q3b remains an unverified renderer safety check after repeated Codex blocks. The shared matrix-copy diagnostic and Platinum generated non-void fallthrough also remain unresolved. The warning counts are unchanged from the earlier clean builds. [Q3b](#3--renderer-safety) · [Platinum warning comparison](.work/quality/Q7c/warning-delta.log) · [SoulSilver warning comparison](.work/quality/Q7d/warning-delta.log)

**Deferred coverage**

- V01 remains open for automatic verifier coverage enforcement. Both focused verification runs had nonzero decoder, display-list and texture coverage with no reported mismatches. Release settings were restored in both isolated replay trees.
- G03 still needs camera tilt and particles inspected during the Spear Pillar transition. G10 still needs visual inspection of windows and fades during the Geonet transition.
- LeakSanitizer failed to start in the current environment. G11 still needs a network-enabled two-peer trade. The fake-peer checks covered retries, delivery and teardown.
- Physical PSP tests, full replay matrices and hosted CI remain unverified for the candidate. The PPSSPP logs contain elapsed emulator times and no per-frame latency data. Verification runs added 54.839 s in Spear Pillar and 22.750 s in Geonet, each based on one replay pair. M06–M09 remain open. [Timing evidence](.work/quality/Q6c/timing.txt)
- L08 remains open for the full reconciliation of the original 19 findings. Q8a covers the short review only.

## Original review backlog · reference only

Source *soft eng review(1).txt*, sections 3–18. F numbers refer to findings. The five phases follow section 17. The historical log and original checks below remain intact.

## Resume the interrupted runs

- [x] **S01** Package the staged SoulSilver link under `.work/quality/soulsilver/.work/tree/test_out/soulsilver-native-core/nitromain-perf` using the isolated tree and `scripts/phases.sh` finish_build. Check EBOOT audit and pspoke.cfg. Stop before replays.
- [x] **S02** Run SoulSilver smoke only. Check bounded exit, current log and release restoration. Credit the matching replay below if inputs match.
- [x] **S03** Capture Floaroma twice with the fixed Platinum clock and identical save copies. Check Journal dismissal, arch and screenshot delta.
- [x] **S04** Repeat S03 for Oreburgh. Check belt pixels and Journal dismissal.

## Phase 1 · Correctness and data integrity

### Save recovery and reads · F4, F6, F19

- [x] **A01** Verify suspend invalidates the old stream before use. Publish a reopened save only after exact size validation.
- [x] **A02** Simulate missing storage on resume. Assert explicit failure, no stale access and successful retry.
- [x] **A03** Replace the save with a truncated file during suspend. Reject it without writes, then retry with a valid replacement.
- [x] **A04** Test missing save initialization and failed creation. Verify no usable partial file is published.
- [x] **A05** Test invalid existing save sizes on both sides of the expected length. Preserve the original bytes.
- [x] **A06** Inject short writes and check the reported failure and saved bytes.
- [x] **A07** Inject flush failure and check that the operation cannot report success.
- [x] **A08** Exercise uncached reads independently. Capture errors before clearerr and distinguish short reads from EOF.
- [x] **A09** Fail uncached reopen, then retry with two logical files. Check positions and stream generation.

### Wireless completion · F11, F19

- [x] **W01** Reserve callback space before mutation. Check accepted operations complete once and rejected ones leave state unchanged.
- [x] **W02** Exercise 31, 32 and 33 pending callbacks. Check queue-full reporting and delivery order.
- [x] **W03** Enqueue from inside a callback. Verify no silent loss, duplication or stuck operation.

### Release and diagnostic correctness · F7, F15–17

- [x] **C01** Test release → scripted → release keyboard linking. Require normal OSK present and scripted OSK absent in the restored ELF.
- [x] **C02** Interrupt a scripted build. Check the next release excludes test input, warp, frame bounds and verifier objects.
- [x] **C03** Feed clean-exit logs with normal and PURE decoder mismatches to the verdict function. Both must fail.
- [x] **C04** Test list, texture and math oracle mismatches, positive mismatch counts and clean control logs.
- [x] **C05** Verify lighting arguments match SDK widths and signedness without unsafe casts. Run lighting fixtures.
- [x] **C06** Link cache-disabled SoulSilver profiling. Require zero read statistics and no unresolved FullDexTakeReads.

## Phase 2 · Automated quality baseline

### Host and CI · sections 11–13

- [x] **H01** Run bash tests/host.sh. Record exact pass count and fixture checksum.
- [x] **H02** Run bash tests/host.sh --sanitize with ASan and UBSan. Record leak detector status separately.
- [x] **H03** Run bash tests/host.sh --analyze. Record GCC analyzer scope and diagnostics.
- [x] **H04** Inspect the ROM-free CI workflow for normal, sanitized and analyzer runs. Verify a hosted result when available.
- [x] **H05** Baseline project warnings separately from SDK noise. Check Wall, Wextra, format=2, shadow, undef, cast-align and pointer-arith.
- [x] **H06** Check strict and missing prototypes plus implicit declarations in owned C. Reject new warnings without global SDK Werror.
- [x] **H07** Report old-style casts and non-virtual destructor warnings in owned C++. Track existing debt separately.
- [x] **H08** F9 Add or check printf attributes on custom loggers. Prove a mismatched argument fails a compiler fixture.
- [x] **H09** F9 Correct one group of variadic format mismatches. Repeat per logger until the baseline is clear.
- [x] **H09b** F9 Correct the SAS stats line’s 14 `snprintf` mismatches. Recheck both ports and carry forward the remaining `printf` sites.
- [x] **H09c** F9 Verify and correct the remaining five H05 `printf` sites and recheck the format baseline.
- [x] **H10** Run ShellCheck on changed build and test scripts. Record actionable findings.
- [x] **H11** Run Ruff on changed build, translation and test scripts. Record actionable findings.
- [x] **H12** Evaluate Clang-Tidy on one owned translation unit. Record compatible checks and false positives.
- [x] **H13** Evaluate Cppcheck on one owned module. Record reproducible diagnostics.

### Build isolation · F7, F15, F16

- [x] **B01** Document the supported flag combinations and defaults in one configuration contract. Include dependencies and incompatible flags.
- [x] **B02** Check output isolation or flag fingerprints for release, development and scripted builds. Change a flag without touching source and verify rebuild.
- [x] **B03** Touch a shared header and verify -MMD -MP rebuilds affected application objects only.
- [x] **B04** Repeat dependency checks for renderer wrappers and verification objects. Check removed headers do not break clean builds.
- [x] **B05** Check source, patch, script and dependency fingerprint invalidation. Preserve toolchain hashes and loader rejection before replacement.

- [x] **K01** Platinum — Clean release with strict renderer compilation and loader audit.
- [x] **K02** Platinum — Development build with profiling and a log sample.
- [x] **K03** Platinum — Cache-disabled diagnostic build and read smoke check.
- [x] **K04** Platinum — Development to release transition. Confirm diagnostic code is absent.
- [x] **K05** SoulSilver — Clean release with strict renderer compilation and loader audit.
- [x] **K06** SoulSilver — Development build with profiling and a log sample.
- [x] **K07** SoulSilver — Cache-disabled diagnostic build and read smoke check.
- [x] **K08** SoulSilver — Development to release transition. Confirm diagnostic code is absent.
### Failure injection · F8, F19

- [x] **T01** Read across a ROM cache block boundary. Verify bytes, position and EOF behavior.
- [x] **T02** Inject cache refill and reopen failures. Confirm partial reads and retry semantics.
- [ ] **T03** Reject invalid or closed handles. Check a failed handle allocation leaves the shared stream usable.
- [ ] **T04** Force optional cache allocation failure. Verify bounded fallback and correct reads.
- [ ] **T05** Use fake transport and controlled time to test duplicate and out-of-order packets.
- [ ] **T06** Drop acknowledgments. Check retry timing, retry limit and single delivery.
- [ ] **T07** Expire a peer and disconnect mid-trade. Assert cleanup and terminal callbacks.
- [ ] **T08** Repeat wireless initialization and shutdown. Check queues, resources and stale callbacks.
- [ ] **T09** Force renderer allocation failures. Verify fallback, retry bounds and cleanup.
- [ ] **T10** Try evicting queued resources. Verify reclamation waits for the GPU fence.
- [ ] **T11** Stress GPU synchronization under pressure. Check list limits and completion without use after free.
- [ ] **T12** F8 Add diagnostic byte cursors and remaining-length checks before each command and operand.
- [ ] **T13** F8 Exercise truncated and inconsistent lists, including a missing final operand. Require bounded rejection.
- [ ] **T14** F8 Check misaligned inputs using fixed-size memcpy loads. Compare aligned output under UBSan.
- [ ] **T15** F8 Measure validation overhead before choosing hot-path release checks. Document remaining assumptions.

### Private replay baseline · F18 and section 17

Use `tests/run.sh --only NAME` in isolation with the matching inputs from `tests/README.md`. Each ID is one scenario. Require the intended screen or event, clean verdict and preserved save. Inspect Apricorn and VS Recorder specifically for incorrect Bag and Options screens. Compare the inventory against `--list` after changes. A skip is still open.

#### Platinum

- [x] **PT01** `spear-pillar`
- [ ] **PT02** `boot`
- [ ] **PT03** `quit-combo`
- [ ] **PT04** `fast-forward`
- [ ] **PT05** `weather-snow`
- [ ] **PT06** `weather-sand`
- [x] **PT07** `oreburgh-belts`
- [ ] **PT08** `weather-ash`
- [ ] **PT09** `weather-thunder`
- [x] **PT10** `floaroma-gate`
- [ ] **PT11** `ug-trap-cancel`
- [ ] **PT12** `ug-shops`
- [ ] **PT13** `bag-dial-cancel`
- [ ] **PT14** `pc2f-confirm-cancel`
- [ ] **PT15** `underground`
- [ ] **PT16** `sing-double`
- [ ] **PT17** `move-relearner`
- [ ] **PT18** `start-menu-exit`
- [ ] **PT19** `fly`

#### SoulSilver

- [x] **SS01** `smoke`
- [ ] **SS02** `pc`
- [ ] **SS03** `catch`
- [ ] **SS04** `easychat`
- [ ] **SS05** `pokedex`
- [ ] **SS06** `apricorn`
- [ ] **SS07** `vs-recorder`
- [ ] **SS08** `trainer-card`
- [ ] **SS09** `options`
- [ ] **SS10** `options-confirm`
- [ ] **SS11** `options-quit`
- [ ] **SS12** `options-b`
- [ ] **SS13** `options-scene`
- [ ] **SS14** `options-nochange`
- [ ] **SS15** `options-after`
- [x] **SS16** `geonet`
- [ ] **SS17** `gym-pryce`
- [ ] **SS18** `ice-mahogany`
- [ ] **SS19** `move-reminder`
- [ ] **SS20** `dowsing`
- [ ] **SS21** `frontier-factory`
- [ ] **SS22** `frontier-tower`
- [ ] **SS23** `frontier-hall`
- [ ] **SS24** `frontier-castle`
- [ ] **SS25** `frontier-arcade`
- [ ] **SS26** `feature-mail`
- [ ] **SS27** `feature-mailbox`
- [ ] **SS28** `feature-ball-capsule`
- [ ] **SS29** `feature-photo-album`
- [ ] **SS30** `feature-hall-of-fame`
- [ ] **SS31** `feature-photo-studio`
- [ ] **SS32** `feature-pal-pad`
- [ ] **SS33** `feature-safari-areas`
- [ ] **SS34** `feature-safari-objects`
- [ ] **SS35** `rocket-radio-tower`
- [ ] **SS36** `qol-friendship-evo`
- [ ] **SS37** `qol-trade-item-evo`
- [ ] **SS38** `qol-trade-level-evo`
- [ ] **SS39** `qol-repel-yes`
- [ ] **SS40** `qol-repel-no`

## Phase 3 · Architecture consolidation

### Wireless, state and ownership · F3, F5, F10–13

- [ ] **D01** Group wireless session, peer and queue state. Check reset and lifetime across two sessions.
- [ ] **D02** Isolate PSP networking and socket cleanup in the transport adapter. Test startup rollback with a fake.
- [ ] **D03** Separate packet, session, acknowledgment and retry rules from WM. Supply time explicitly and run deterministic protocol tests.
- [ ] **D04** Keep Nintendo WM translation and callback dispatch behind a narrow interface. Run W02 and W03.
- [ ] **D05** Document save stream ownership, resume generation, publication and close responsibilities in both ports.
- [ ] **D06** Enforce the shared ROM handle contract. Each logical file owns validity and position. Closing one must leave its sibling readable.
- [ ] **D07** Confine SDK casts to adapters. Preserve SoulSilver locking, translated compatibility and registration requirements.
- [ ] **D08** Measure SoulSilver per-file allocation cost and fragmentation before considering a bounded pool.
- [ ] **D09** Compare both binary parsers. Share identical table bounds and overflow checks. Test malformed offsets.
- [ ] **D10** Check shared seek, read length, error and cache rules against both adapters. Keep per-game instrumentation local.
- [ ] **D11** Group ROM cache state and document invalidation, field allocation and stream lifetime.

### Renderer and module boundaries · F1–3, F10

- [ ] **R01** Separate metrics from rendering. Compare output with profiling enabled and disabled.
- [ ] **R02** Group FullDex mutable state. Verify scene reset and layout changes cannot leak prior state.
- [ ] **R03** Isolate Platinum scene selection. Test a field, battle and transition decision.
- [ ] **R04** Isolate SoulSilver scene selection. Test window and transition decisions.
- [ ] **R05** Separate texture cache allocation, validation and eviction behind a small interface. Check generation tracking.
- [ ] **R06** Separate geometry cache lifetime and reuse. Verify hits and invalidation against uncached output.
- [ ] **R07** Separate command list construction and submission. Verify capacity checks.
- [ ] **R08** Separate GPU synchronization and retirement. Verify fence ordering.
- [ ] **R09** Separate screen composition from layout. Check layering and blending.
- [ ] **R10** Isolate display modes and scaling. Verify visible boundaries in each supported layout.
- [ ] **R11** Audit stateful header implementations including .inc files. Move one coherent implementation per pass to C or C++ where practical. Justify measured inline exceptions.
- [ ] **R12** Map shared, per-game, translation, platform and probe ownership. Identify production code hidden behind experimental names.
- [ ] **R13** After dependency and replay checks, review one misleading name per pass. Update consumers and verify both builds. Include wm_absent, render-fastcompare, backup, audio and nitromain-perf names.

## Phase 4 · Graphics and performance

### Verification and VRAM · F14, F17, F19

- [ ] **V01** Emit structured checked and mismatch totals per verifier. Fail requested verification on missing or zero coverage and nonzero mismatches.
- [x] **V02** Run Platinum spear-pillar with --verify-renderer. Check counters, normal replay agreement and release restoration.
- [x] **V03** Run SoulSilver geonet with --verify-renderer. Check counters, texture reduction, normal replay agreement and release restoration.
- [ ] **V04** Compare translated VRAM writes through a function argument against full texture validation.
- [ ] **V05** Modify one texture twice in a frame. Require OPT_TEX_VERIFY agreement.
- [ ] **V06** Change only the palette. Check optimized and full validation agree.
- [ ] **V07** Remap memory banks. Check texture generation and invalidation against full validation.
- [ ] **V08** Rebind the same texture before and after a GPU fence. Check contents and lifetime.

### Visual checkpoints · F18

For each scene use identical inputs, emulator backend, clock and layout. Inspect and approve private references before comparison. Keep at least two timed frames for motion. Use `tests/checkpoint.py` with a documented region and tolerance plus the named semantic check. Record frame IDs and deltas. Split capture and comparison when needed.

- [ ] **G01** Test the comparator with known good, altered, missing and malformed images. Reject self-comparison and missing budget evidence.
- [ ] **G02** Platinum intro — portal visibility and composition.
- [ ] **G03** Spear Pillar — portal, camera tilt, particles and blending through the transition.
- [ ] **G04** Weather — snow visibility and movement.
- [ ] **G05** Weather — ash visibility and movement.
- [ ] **G06** Weather — rain and thunder visibility.
- [ ] **G07** Weather — sand visibility and movement.
- [ ] **G08** Battle — sprite positions, attack effects and transparency.
- [ ] **G09** FullDex — field boundaries and screen arrangement across a layout change.
- [ ] **G10** SoulSilver — geometry, windows and fades across a transition.
- [ ] **G11** Wireless — run a network-enabled two-peer trade. Check both final states, completion and animation. Sandbox sockets were denied.

### Budgets and hardware · section 14

Use one scene and one device per measurement. Record model, clocks, build, layout, inputs, sample count and baseline. Set explicit limits from measurements and record regressions. Keep emulator workload data separate from physical PSP timings.

- [ ] **M01** Record ELF code, data and BSS sizes. Account for the backdrop and optional field cache without double counting.
- [ ] **M02** Measure game heap peaks and thread stack high-water marks.
- [ ] **M03** Measure texture and geometry peak bytes, allocation failures, retries and evictions.
- [ ] **M04** Record Memory Stick cache blocks, read time, minimum free RAM and largest contiguous block.
- [ ] **M05** Record GPU list peak versus capacity and synchronization time.
- [ ] **M06** Collect per-frame samples and report median, p95, p99 and worst latency. Keep averaged FPS separate.
- [ ] **M07** Compare optimized and reference runs for texture and geometry hit rates and frame costs.
- [ ] **M08** Capture a physical Platinum baseline for Spear Pillar including the attack slowdown.
- [ ] **M09** Capture a physical SoulSilver baseline for a transition. Repeat per available model before compatibility claims.
- [ ] **M10** Check budget enforcement with one known overrun and one passing fixture.

## Phase 5 · Maintainability

- [ ] **L01** Apply .clang-format to one touched module per pass. Check the diff for unrelated churn.
- [ ] **L02** Document module owners, interfaces, resource lifetimes and dependency direction.
- [ ] **L03** Document supported build commands, diagnostics, flag transitions and restoration checks against B01.
- [ ] **L04** Verify obsolete renderer and probe implementations have no consumers before retirement. Preserve active probes.
- [ ] **L05** Consolidate one duplicated build rule per pass. Compare flags, library order and loader audit.
- [ ] **L06** Add contributor guidance for ownership, bounds, alignment, integer overflow, stack, GPU lifetime, warnings and regression evidence.
- [ ] **L07** Update architecture and PSP hardware integration docs with storage, suspend, wireless, memory and profiling constraints.
- [ ] **L08** Reconcile the original 19 findings and section 17 with this log. Record unresolved risks and upstream versus fork responsibility.
- [x] **L09** Run final whitespace and host checks. Schedule sanitizer, analyzer and clean builds separately using their existing IDs.

## Session log

| Date | ID | Revision and local changes | Command and result | Evidence or blocker | Next |
|---|---|---|---|---|---|
| 2026-12-27 | Plan | Existing uncommitted work | Checklist expanded only | Earlier results below | S01 |
| 2026-12-27 | S01 | 3d378cd + staged ROM fix and app Makefile, earlier renderer rules | `finish_build`, binary comparison, default config and packaged loader audit passed | `.work/quality/soulsilver/.work/tree/logs/S01-package.json` and `S01.sha256` | S02 |
| 2026-12-27 | S02, SS01 | 3d378cd + isolated S01 copy | `group.sh soulsilver S02 smoke` passed, area loaded and clean bounded exit. Release relink with probe frames 0 passed loader audit and matched S01 byte for byte. | `.work/quality/S02/tests/` smoke.log, smoke.png, restore.log, audit.json | S03 |
| 2026-12-27 | S03, PT10 | 3d378cd + scripted noon clock on staged Platinum | `time.sh` twice and `tests/checkpoint.py` passed. Both reached map 426 with the arch visible and Journal clear. Identical PNGs, unchanged fixture. | `.work/quality/S03a/tests/` and `.work/quality/S03b/tests/` | S04 |
| 2026-12-27 | S04, PT07 | 3d378cd + scripted noon clock on staged Platinum | `time.sh` twice and `tests/checkpoint.py` passed. Both exited cleanly, Journal clear, 10,413 teal pixels per capture, identical PNGs and unchanged fixture. | `.work/quality/S04a/tests/` and `.work/quality/S04b/tests/` | A01 |
| 2026-12-27 | A01 | 3d378cd + shared backup driver and save-resume tests | Reproduced stale pointer, detached before reopen. Exact size, identification, retry and shutdown passed with host C99, GCC analyzer and ASan/UBSan (leak checks off). Both staged PSP object compiles passed. | `tests/shared/save-resume.c` and `.work/quality/A01/`. Earlier replays predate this change. Hardware pending. | A02 |
| 2026-12-27 | A02 | 3d378cd + shared driver and new host test | GCC C99 with -fanalyzer and ASan/UBSan (leaks off) passed. Missing path rejected reads and writes, original byte intact, automatic retry succeeded without another resume. | `tests/shared/save-resume.c` testUnavailableStorage, host simulation only | A03 |
| 2026-12-27 | A03 | 3d378cd + testTruncatedReplacement | GCC C99 -fanalyzer and ASan/UBSan (leaks off) passed. Rejected reads and writes on a 524,287-byte save, verified every byte and length, then retried successfully on a valid replacement. | `tests/shared/save-resume.c` host simulation | A04 |
| 2026-12-27 | A04 | 3d378cd + save creation tests | GCC C99 -fanalyzer and ASan/UBSan (leaks off) passed. Verified erased 512 KiB save, denied creation, stalled write, failed cleanup, rejection of leftover partial file and retry after removal. | `tests/shared/save-create.c` mocked PSP I/O | A05 |
| 2026-12-27 | A05 | 3d378cd + testExistingSaveSize | GCC C99 -fanalyzer and ASan/UBSan (leaks off) passed. Startup rejected 524,287 and 524,289 bytes, accepted 524,288. Verified every byte and EOF in all three cases. | `tests/shared/save-resume.c` host files and shared startup code | A06 |
| 2026-12-27 | A06 | 3d378cd + testShortWrite | GCC C99 -fanalyzer and ASan/UBSan (leaks off) passed. SEND and SEND_VERIFY reported failure once for a 3-of-4-byte write. Three bytes persisted after close. Explicit retry succeeded. Verified every byte and EOF after both attempts. | `tests/shared/save-resume.c` host injection, no rollback guarantee | A07 |
| 2026-12-27 | A07 | 3d378cd + testFlushFailure | Both modes reported failure to caller and callback, retry persisted. GCC C99 -fanalyzer and ASan/UBSan (leaks off) passed. Test caught an isolated driver copy ignoring fflush errors. | `tests/shared/save-resume.c` host injection | A08 |
| 2026-12-27 | A08 | 3d378cd + uncached read tests | GCC C99 -fanalyzer and ASan/UBSan (leaks off) passed. A stdio error returned -1. Premature EOF failed even for zero bytes, while logical EOF succeeded at the same offset. Checked buffer boundaries and per-handle status. | `tests/shared/rom-uncached.c` Platinum host adapter and shared read helper | A09 |
| 2026-12-27 | A09 | 3d378cd + testSharedReopen | GCC C99 -fanalyzer and ASan/UBSan (leaks off) passed. Both positions survived failed reopen. Retry through second handle restored shared reads until next resume. Closing first left second readable. | `tests/shared/rom-uncached.c` Platinum host adapter and shared read helper | W01 |
| 2026-12-27 | W01 | 3d378cd + wm-requests host test and runner | SetEntry, StartParent, Reset and SetMPDataToPortEx rejected without mutation at capacity. Each accepted request completed once with dispatch before reset. Host 32, analyzer 8, ASan/UBSan 32 passed (leaks off). | `.work/quality/W01/` logs. Mock radio, explicit cancellation excluded. | W02 |
| 2026-12-27 | W02 | 3d378cd + distinct IDs in `tests/shared/wm-queue.c` | Batches of 31, 32 and 32 drained once each in FIFO order. Both 33rd requests returned SEND_QUEUE_FULL at depth 32. Full capacity recovered. `bash tests/host.sh` 32 passed, `--sanitize` ASan/UBSan 32 passed (leaks off), `--analyze` 8 passed. | Host queue, simulated time. `.work/quality/W02/{host,retry-sanitize,gcc-analyze}.log`. Retried with direct GCC for read-only ccache and local container sanitizer libraries for missing host runtimes. | W03 |
| 2026-12-27 | W03 | 3d378cd + reentrant dispatch test in `tests/shared/wm-queue.c` | Callback queued a follow-up with 8 radio events pending. All 41 IDs arrived once in order. Follow-up pending at 1999 µs, delivered at 2000 µs, queue empty through 3000 µs. `bash tests/host.sh` 32 passed, `--sanitize` ASan/UBSan 32 passed (leaks off), `--analyze` 8 passed. | `.work/quality/W03/{host,sanitize,analyze}.log`. Simulated clock and radio events, direct GCC and local container sanitizer libraries. | C01 |
| 2026-12-27 | C01 | 3d378cd + working Platinum Makefile, osk.c and keyboard-link.sh | PSP GCC 15.2.0, `make DEV=0 native-app.elf` with platinum_flags, toggling -DPSP_NATIVE_SCRIPTED_INPUT off/on/off. All 3 `bash tests/keyboard-link.sh` checks passed. Maps loaded osk.o → osk_scripted.o → osk.o. Both objects survived. Restored ELF had only the normal marker and matched the first release byte for byte. `bash tests/host.sh` 32 passed, `--sanitize` 32 (leaks off), `--analyze` 8. Both shell syntax checks passed. | `.work/quality/C01/` ELFs, maps, checks and logs. Isolated check-platinum copy, matching Makefile and osk.c, other objects reused via make -o. Forced links only, no runtime test. | C02 |
| 2026-12-27 | C02 | 3d378cd + working Platinum build rules, input.c and renderer | Ran tests/run.sh helpers verify_renderer and plat_build (weather-snow, 13000 frames). Sent SIGINT to make at psp-fixup-imports after saving the scripted link. Ran scripts/platinum.sh renderer and app steps in place with DEV=0. ELF and map comparison confirmed script, warp wrapper, bounded exit and all four verifier objects only in scripted link despite stale files. Release keyboard and PBP format passed. `bash tests/host.sh` 32 passed, `--sanitize` 32 (leaks off), `--analyze` 8. Both build scripts passed bash -n. | `.work/quality/C02/` transition.check, ELFs, maps, nm and logs. Isolated C01 copy, reused base objects, refreshed input and renderer. Platinum link and package only, no runtime test. | C03 |
| 2026-12-27 | C03 | 3d378cd + working tests/run.sh and replay checks | Called `judge` from tests/replay-checks.sh with the runner’s result function. Separate normal and PURE DECODE-ORACLE mismatch logs followed by a clean bounded exit each returned FAIL traps=1. Clean exit alone returned PASS. `bash tests/host.sh` 32 passed, `--sanitize` 32 (leaks off), `--analyze` 8. Replay fixtures passed in both suites. `bash -n` passed for runner and both replay scripts. | `.work/quality/C03/` control.log, normal.log, pure.log, verdicts.log and suite logs. Synthetic host logs only, local container sanitizer libraries. | C04 |
| 2026-12-27 | C04 | 3d378cd + tests/replay-checks.sh and tests/shared/replay-checks.sh | Reproduced false PASS for clip=1/500 followed by a clean exit. Updated judge to reject positive mismatch numerators in all six OPT-ORACLE ratios. Clean ratios with boxfallback=3 passed. List and texture mismatch lines and positive counts failed as expected. All 48 cases passed via `bash -x tests/shared/replay-checks.sh .work/quality/C04/after`. `bash tests/host.sh` 32 passed, `--sanitize` 32 (leaks off), `--analyze` 8. Both replay scripts passed bash -n and git diff --check. | `.work/quality/C04/` before.log, fixture.log and suite logs. Synthetic host logs, local container sanitizer libraries. | C05 |
| 2026-12-27 | C05 | 3d378cd + working lighting.h and updated tests/shared/lighting.cpp | PSP GCC 15.2.0: both ports passed `make check-lighting check-renderer` with a local types.mk probe. Confirmed unsigned 32-bit u32, matching pixel and palette pointers and exact luminous signature. Both PSP fixture compiles passed with conversion and sign-conversion errors enabled. Old unsigned pointer signature failed as expected. `bash tests/host.sh` 32 passed, `--sanitize` 32 (leaks off), `--analyze` 8. Both lighting fixtures ran in both host suites. | `.work/quality/C05/` types.cpp, types.mk, negative.log and build logs. PSP compile only. SDK macro and register warnings. Extra host -Werror=conversion flagged two bounded lround results in lighting-cache.cpp (±4096). | C06 |
| 2026-12-27 | C06 | 3d378cd + working SoulSilver Makefile, frame.c, romfs.c and shared ROM headers | Isolated S02 inputs, rebuilt DEV renderer and profile-sensitive app objects. PSP GCC `make DEV=1 PSP_NATIVE_PLAY=1 PSP_NATIVE_PROBE_FRAMES=0 FRAME_DUMP_CFLAGS=-DNO_ROM_CACHE ss-native-main.elf` passed. Normal link retained [PERF] and discarded unused FullDexTakeReads. Second link with `-Wl,--require-defined=FullDexTakeReads` resolved it from romfs.o. `psp-nm -u` showed no unresolved FullDexTakeReads in either ELF. `psp-objdump` confirmed zero stores through a0/a1/a2. Host rom-uncached fixture reset all three nonzero values. `bash tests/host.sh` 32 passed, `--sanitize` 32 (leaks off), `--analyze` 8. | `.work/quality/C06/` link.check, profile and required maps, reads.asm, symbol lists and suite logs. Reused staged libraries. Host fixture uses Platinum adapter and shared header. PSP link and disassembly only. | H01 |
| 2026-12-27 | H01 | 3d378cd + working tests/host.sh and local test inputs | `CC=/usr/bin/gcc CXX=/usr/bin/g++ bash tests/host.sh` exited 0 with 32 distinct PASS lines. All five SoulSilver saves passed `sha256sum -c`. Before and after manifests matched byte for byte. SHA-256 of `LC_ALL=C sha256sum tests/fixtures/soulsilver/*.sav` output was `f32ff9139da8d811b11740e030f7ee33a053ecac9324d280d4c30a3fcfdd987c`. | `.work/quality/H01/` host.log, before.sha256, after.sha256 and verify.log. Normal host run only. | H02 |
| 2026-12-27 | H02 | 3d378cd + working tests/host.sh and local test inputs | GCC 16.2.1 with temporary compiler wrappers and local container sanitizer libraries. `ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 bash tests/host.sh --sanitize` exited 0 with 32 distinct PASS lines and no ASan or UBSan diagnostics. | `.work/quality/H02/` sanitize-leaks-0.log, sanitize-leaks-1.log and leak-probe.log. Leak detection unverified. With detect_leaks=1 the suite stopped before the first PASS. An empty C program reproduced LeakSanitizer thread attach failure (errno 1). | H03 |
| 2026-12-27 | H03 | 3d378cd + working tests/host.sh and host fixtures | `CC=/usr/bin/gcc bash tests/host.sh --analyze` exited 0. GCC 16.2.1 compiled all 8 C99 fixtures with `-fanalyzer -Werror`: save-create, save-resume, wm-queue, wm-requests, pdp-transport, rom-uncached, rom-cache and config. All 8 passed. No diagnostics (0 bytes on stderr). | `.work/quality/H03/` compiler.log, analyze.log, diagnostics.log and exit-code.txt. Static analysis covered the host fixtures and included production code with PSP stubs. | H04 |
| 2026-12-27 | H04 | 3d378cd + working .github/workflows/host.yml, tests/host.sh and fixtures | Parsed host.yml with PyYAML BaseLoader. Push and pull_request run ubuntu-latest with contents read, checkout@v4 and persist-credentials off. Verified `bash tests/host.sh`, `bash tests/host.sh --sanitize` (ASan/UBSan), `CC=gcc bash tests/host.sh --analyze` (-fanalyzer -Werror). `bash -n tests/host.sh` passed. Normal host run in isolated source copy without fixtures, ROMs or emulator passed 32 checks. | `.work/quality/H04/` workflow.log and normal.log. Hosted result unavailable. GitHub Actions page inaccessible and API DNS failed. Local origin/main lacks this workflow. Workflow and tests/shared/ checkpoint-test.py, pdp-transport.c, scene-rules.cpp, texture-reduction.cpp and wm-requests.c are untracked. | H05 |
| 2026-12-27 | H05 | 3d378cd + working port, tests and staged C02/C06/S02 headers | Added `-Wall -Wextra -Wformat=2 -Wshadow -Wundef -Wcast-align -Wpointer-arith` for this scan. GCC 16.2.1 `bash tests/host.sh` via CC/CXX wrappers passed 32 checks with 4 project warnings at 3 shadow sites. PSP GCC 15.2.0 compiled 99 units (27 Platinum, 56 SoulSilver, 16 shared). Project 683 warnings at 403 file/line/column/option sites, including 121 cast-align, 42 shadow and 19 format sites. Zero undef or pointer-arith sites. Separately, Nitro SDK 20,855 warnings at 410 sites, PSP SDK 0, staged game headers 69 at 8 sites. | `.work/quality/H05/` baseline.txt, summary.tsv, psp-project.tsv, host-project.tsv, diagnostics.tsv, all.tsv, sources.tsv and per-unit .cmd/.log files. Source-matched app, renderer, services and selected helpers. Used current backup.c after staged mismatch. Compile baseline only, generated game and diagnostic variants outside scope. | H06 |
| 2026-12-27 | H06 | 3d378cd + working C inputs and staged H05 dependencies | `python3 -B .work/quality/H06/recheck.py .work/quality/H06/replay` compiled 88 PSP C units and passed 32 host checks. PSP project had 919 missing-prototype warnings (613 in missing.c), 2 strict-prototype warnings in sim_config_prj.h and 1 implicit CARD_SpiWaitGetStatus in fieldmap_native.c. Host had 64 missing-prototype warnings including 4 WM extracts. Replay matched 986 existing project diagnostics. Gate rejected all 3 warning fixtures and a same-count replacement, accepted a line move and SDK-only control. | `.work/quality/H06/` README.md, baseline.tsv, diagnostics.tsv, replay.log, controls.log and replacement.log. Local comparison uses H05 staging and checks source matches. SDK and game header warnings separate. No global SDK Werror. | H07 |
| 2026-12-27 | H07 | 3d378cd + working port and tests, verified C02/C06 inputs | `python3 -B .work/quality/H07/scan.py .work/quality/H07/run` then report.py on run with `-Wold-style-cast -Wnon-virtual-dtor`. PSP G++ 15.2.0 compiled 11 objects. Project casts 991 occurrences at 497 sites. Host G++ 16.2.1 had 113 at 60 sites across 12 C++ invocations. All 32 host checks passed. 499 distinct project cast sites combined, zero project destructor warnings. | `.work/quality/H07/` README.md and run/{inputs,baseline,external,summary,diagnostics}.tsv. All 11 sources and 41 project includes matched H05 hashes and working files. Separately, melonDS 48 casts and 4 destructor warnings at one GPU2D.h site, Nitro SDK 64 casts at 2 sites, generated 42 at 1 site, PSP SDK zero. H05 C++ scope only, no PSP link or runtime. | H08 |
| 2026-12-27 | H08 | 3d378cd + working port, patches, tests and new shared memlog.h | Centralized PSPNativeMemLog with printf format indices 1 and 2. GCC/G++ 16.2.1 and PSP GCC/G++ 15.2.0 accepted the correct call and rejected a string for %u under -Werror=format in C and C++. `bash tests/host.sh` and --sanitize each passed 34 checks, --analyze passed 8. `python3 -B .work/quality/H08/check.py .work/quality/H08/verified` compiled 31 PSP objects and verified both move patch hunks. | `.work/quality/H08/` README.md, host-final.log, sanitize.log, analyze.log, verified/ and format.tsv. One newly exposed PSPNativeMemLog mismatch in sas_out.c:374 (%u vs u32), 14 existing snprintf warnings at 541. H05 subset, no PSP link or runtime. Leak detection disabled as in H02. | H09 |
| 2026-12-27 | H09 | 3d378cd + H08 memlog.h and working sas_out.c | Changed five PSPNativeMemLog %u conversions to %lu for PSP unsigned long values. `python3 -B .work/quality/H09/check.py after` with PSP GCC 15.2.0 and -Wformat=2 compiled Platinum and SoulSilver audio objects with tracing off and on. Per port, logger warnings fell from 1 to 0 normally and 5 to 0 with tracing. No new warnings. Host GCC 16.2.1 passed 34 standard checks, 34 ASan/UBSan checks with leaks disabled and 8 analyzer checks. | `.work/quality/H09/` README.md, before/ and after/ commands, logs, inputs.tsv and format.tsv, comparison.txt, host.log, sanitize.log and analyze.log. 14 existing snprintf sites remain at line 541. Object compilation only on PSP, no link or runtime replay. | H09b |
| 2026-12-27 | H09b | 3d378cd + working H08/H09 audio inputs and sas_out.c | Corrected 14 %u conversions to %lu in PSPNativeSasStatsLine. `python3 -B .work/quality/H09b/check.py after strict` compiled Platinum and SoulSilver audio objects with tracing off and on under PSP GCC 15.2.0 -Wformat=2 -Werror=format. Each went from 14 format warnings to 0. H09 inputs and diagnostics reproduced before editing. Host formatter fixture passed, 34 regular and 34 ASan/UBSan checks passed with leaks disabled, 8 analyzer checks passed. | `.work/quality/H09b/` README.md, before/ and after/ commands and logs, comparison.log, stats.c, host.log, sanitize.log, analyze.log and remaining.tsv. No new warnings. 314 other SDK/upstream warnings per object. PSP compile only, no link or runtime replay. Five H05 printf sites carried forward. | H09c |
| 2026-12-27 | H09c | 3d378cd + working H08/H09 inputs and three diagnostic printf edits | Corrected 5 unsigned long specifiers in mi_dma.c, native-audio-sound/main.c and g2d_culling_proof.c. `python3 -B .work/quality/H09c/scan.py after after` and `scan.py rest rest` with PSP GCC 15.2.0 -Wformat=2 -Werror=format compiled 3 objects and syntax-checked 96 other units. All 5 H09b sites reproduced before edits. Zero format warnings across the 99 H05 units and host suite. 34 host checks passed normally, with H05 flags and under ASan/UBSan (leaks off). 8 analyzer checks and host diagnostic text checks passed. | `.work/quality/H09c/` README.md, before/, after/, rest/, format-host/, comparison.log, host.log, sanitize.log and analyze.log. No changes to other warnings in the three objects. Project dependencies checked against working bytes. No PSP link or runtime verification. | H10 |
| 2026-12-27 | H10 | 3d378cd + 8 working shell files including untracked tests/keyboard-link.sh and 3 distinct staged copies | `python3 -B .work/quality/H10/scan.py scan` ran ShellCheck 0.12.0 -s bash -x -P SCRIPTDIR -P . and bash -n. All 8 working, 3 index and 4 HEAD versions passed syntax. Working files had 2 warnings and 2 info findings. SC2046 and SC2015 predate the changes. SC2054 and SC2016 reflect intentional sanitizer and Make syntax. 9 focused checks and 34 ASan/UBSan host checks passed, leaks off. | `.work/quality/H10/` README.md, scan/ manifests, JSON, inferred.log, context.log and sanitize.log. No confirmed script defect. Shell inference alone adds SC2148 on the sourced Bash helper. Optional shell directive for standalone lint. Static and isolated host checks only. | H11 |
| 2026-12-27 | H11 | 3d378cd + five modified Python scripts, one staged addition and three untracked helpers | `python3 -B .work/quality/H11/scan.py scan` ran Ruff 0.17.8 on 9 working scripts (19 findings), one identical staged file (1) and 5 HEAD files (17). Direct scan matched. 15 common, 4 on additions, 2 removed. All snapshots parsed. 34 host checks passed. Overlay fixture reproduced 3 unclosed-file warnings at translate2.py:146. An isolated context manager removed all 3 with identical lookup results. RGB and RGBA threshold checks passed. | `.work/quality/H11/` README.md, scan/ reports and manifests, host.log, probe.log and context.log. SIM115 confirmed, B023 callback runs immediately. Added files have three import flags and a shebang/mode mismatch. Review only, no project script fixes or PSP runtime. | H12 |
| 2026-12-27 | H12 | 3d378cd + working Platinum romfs.c, shared ROM headers and uncached fixture | `python3 -B .work/quality/H12/compare.py reviewed` ran Clang-Tidy 23.1.8 on one source. Broad survey showed 32 host and 38 cached MIPS project diagnostics including owned headers. Focused checks reported zero in both and caught both null controls. Length guard verified at 511/512, NameEq is symmetric, table offset bounds checked. Ignored read-only close statuses and positional stats outputs merit review. GCC analyzer, host fixture and ASan/UBSan passed with leak detection off. | `.work/quality/H12/` README.md, reviewed/sites.tsv, commands.sh and check lists, boundary/, initial/, sanitized/, psp-object/ and compatible/. Verified 22 H09c inputs. PSP GCC object built. Clang required a narrower forced include and PSP integer macros. No PSP link or runtime test. | H13 |
| 2026-12-27 | H13 | 3d378cd + working Platinum romfs.c, shared headers and uncached fixture including untracked memlog.h | `bash .work/quality/H13/run.sh reviewed` ran Cppcheck 2.10 twice on the C99 unix64 uncached adapter. Byte-identical logs, one constParameter style suggestion at port/shared/rom_file.h:32, zero errors or warnings. One missingIncludeSystem notice for standard headers only. GCC -fanalyzer object, host build and runtime, ASan/UBSan build and runtime passed. | `.work/quality/H13/` README.md, run.sh, reviewed/{first,repeat,includes}.log, inputs.sha256 and status. Host stubs, leak detection off due to H02. No SDK analysis, PSP link or runtime. | B01 |
| 2026-12-27 | B01 | 3d378cd + working app Makefiles and shared renderer rules | Added docs/BUILD_FLAGS.md and updated docs/DEVELOPING.md. `python3 -B .work/quality/B01/check.py reviewed` passed 28 Make dry-run checks including two expected SoulSilver rejections and duplicate Platinum FieldTask_Run wraps. Keyboard selection fixture passed. Both PSP check-renderer syntax targets passed with staged dependency headers. | `.work/quality/B01/` README.md, reviewed/ logs and input hashes, keyboard-run/ and *-generated.log. Initial direct checks lacked graphics headers. No PSP object build, link, runtime or flag-transition test. | B02 |
| 2026-12-27 | B02 | 3d378cd + working app Makefiles, shared renderer rules, new port/shared/{app,build}-flags.mk and local keyboard fixture | Reproduced stale input, SoulSilver frame/keyboard and both frontend objects. Added content-checked compile, link and renderer flag files. `python3 -B .work/quality/B02/extended.py final` passed 44 Make invocations, 32 PSP C and 12 C++ compiles, 13 unchanged observations and return-to-release hashes. Host keyboard regression passed. | `.work/quality/B02/` README.md, before/ and final/results.tsv, final.log, keyboard-final/status. Same 212 distinct SDK warning lines, zero project warnings. Isolated objects with staged headers. Archive selection invalidated frame.o. No PSP link, package or runtime. | B03 |
| 2026-12-27 | B03 | 3d378cd + working Makefiles, five edited app sources and untracked shared flag rules and memlog.h | `python3 -B .work/quality/B03/probe.py reviewed` passed 8 isolated Make calls and 12 PSP C compiles with -MMD -MP. Touching a private memlog.h rebuilt only frame.o and osk.o per port. input.o and config.o retained timestamps. Both unchanged runs skipped compilation. | `.work/quality/B03/` README.md, reviewed.log, reviewed/observations.tsv, inputs.sha256, Make logs and .d files. 13 input hashes verified. 248 distinct SDK header warnings, zero project warnings. Objects only, no PSP link or runtime. | B04 |
| 2026-12-27 | B04 | 3d378cd + staged SoulSilver wrappers, working renderer.mk and edited shared sources, untracked build-flags.mk and memlog.h | `python3 -B .work/quality/B04/probe.py reviewed` ran 22 isolated Make calls, 56 PSP C++ and 3 C compilations, 24 archive updates. Both ports rebuilt only affected normal and verification objects. Renamed headers passed stale dependency and clean builds. `python3 -B .work/quality/B04/validate.py .work/quality/B04/reviewed` passed exact path checks and 47 input hashes after correcting the probe. | `.work/quality/B04/` README.md, validated.log, reviewed/objects.tsv, archives.tsv, .d snapshots and Make logs. One project warning at g3_handler.cpp:480 repeated 16 times, 3050 SDK header warnings. Copied engine objects. No game link or runtime. | B05 |
| 2026-12-27 | B05 | 3d378cd + working source, patch, SoulSilver script and host fixture edits and untracked shared inputs | `python3 -B .work/quality/B05/inputs.py stamps` passed 3 hits, 13 misses including retry, 7 stamps per case. pins.py pins confirmed 6 unchanged SHA-256 pins, mismatch rejection before extraction, cache smoke and PSP C/C++ object compilation. package.py loader passed 8 positive controls and 12 expected rejections preserving previous EBOOT and config across both ports and output routes. | `.work/quality/B05/` README.md, stamps.log, pins.log, loader/ JSON, host/checks.log (34 passed), baseline/ (11 ShellCheck and 10 Ruff findings identical to HEAD). Offline fetch boundary, no original installer archive, existing staged packages, static loader only. | K01 |
| 2026-12-27 | K01 | 3d378cd + staged renderer inputs, edited Platinum app, shared renderer and local flag and logging files | `bash .work/quality/K01/release.sh clean` compiled 1023/1023 overlays, linked and packaged Platinum DEV=0. PSP GCC 15.2.0 check-renderer and strict release compilation passed. All six renderer members and index matched. Firmware keyboard passed. `python3 -B .work/quality/K01/verify.py clean` verified identical EBOOTs and static loader PASS with 346 sections and 30079928 load bytes. | `.work/quality/K01/` README.md, clean.log, clean/compare-inputs.log, strict logs, package-check.log and dist-audit.json. 25 project warnings including g3_handler.cpp:480, 60 generated and 7615 SDK header warnings in release logs. No runtime test. | K02 |
| 2026-12-27 | K02 | 3d378cd + working Platinum app and renderer, staged profile include and untracked shared inputs | `bash .work/quality/K02/dev.sh clean` passed 1023/1023 overlays, PSP C/C++ compilation, ELF link, packaging and static audit. verify.py confirmed profiling defines, allocator wraps, keyboard and matching DEV EBOOT. sample.sh clean sample01 PPSSPPHeadless 40 plus report.py captured 24 complete 600-frame reports through 14400 updates and 19 paired G3HW samples. | `.work/quality/K02/` README.md, clean/check.log, dist-audit.json, profile.log, sample01/windows.tsv and sample.txt. Timed emulator stop, synthetic save and ROM hashes stable. Negative estimated self time in 8 app and 4 swap buckets, see R01. 25 project, 60 generated and 7839 SDK header warnings, zero new sites vs K01. No hardware timing. | K03 |
| 2026-12-28 | K03 | 3d378cd + working Platinum adapter and Makefile, staged shared ROM headers, edited uncached fixture and local flag and logging files | `EXTRA_CFLAGS=-DNO_ROM_CACHE bash .work/quality/K03/dev.sh uncached` compiled 1023/1023, linked and packaged. Loader audit passed. Host fixture and 7 reads (115215 bytes) passed normally and with ASan/UBSan, leaks off. GCC analyzer passed. Linked FS_ReadFile calls fseek/fread. FullDexTakeReads zeros all outputs. PPSSPPHeadless reached title 4 times in 14400 updates. 23 ROM reports, zero open or read failures. | `.work/quality/K03/` README.md, confirmed.log, uncached/check-retry.log, static/, dist-audit.json, sample01/sample.txt and smoke.log. Timed 40 s emulator check, synthetic save, disabled counters. 25 project, 60 generated and 7839 SDK header warnings, no new sites vs K02. No hardware run. | K04 |
| 2026-12-28 | K04 | 3d378cd + working Platinum Makefile, frame, input, profiling and renderer edits, staged renderer rules and untracked shared includes | `bash .work/quality/K04/dev.sh transition`, then `bash .work/quality/K04/switch.sh transition` in the same isolated tree. 5 stamps and 964/1023 overlay objects retained. Exactly 59 patch targets refreshed. DEV=0 recompiled 23 app and 4 renderer units. `python3 -B .work/quality/K04/check.py transition inspect` passed. All 51 app and renderer objects and 31035 defined symbol names match K01. 96 DEV-only names absent. Six profile markers absent in ELF, PRX and EBOOT. Firmware keyboard and both static loader audits passed. | `.work/quality/K04/` README.md, transition/inspect.log, inspect/objects.tsv, removed.txt, release-audit.json and products.sha256. Release EBOOT 32 bytes larger than K01 with different embedded paths. 13 project, 60 generated and 5574 header warnings, zero new sites. Static checks only. | K05 |
| 2026-12-28 | K05 | 3d378cd + working SoulSilver script, patches, app and renderer edits, staged wrappers and untracked shared Make and logging inputs | `bash .work/quality/K05/release.sh release <private-image>` passed DEV=0, 529/529 game units, ELF link, PRX and EBOOT. strict.sh release passed check-renderer and four strict C++ compiles. Six renderer members, index and window adapter matched. Release link map, firmware keyboard, zero frame bound and package checks passed. Both static audits passed with 247 sections, 31160308 load bytes and two exports. EBOOT hashes matched. | `.work/quality/K05/` README.md, release.log, release/compare-inputs.log, package-check.log, dist-audit.json, warnings.tsv. 37 project diagnostics at 21 known sites including the 64-byte matrix copy. 9 generated, 17 game header, 27 SDK source and 12088 SDK header warnings. Replay reader linked, no script packaged. Static only. | K06 |
| 2026-12-28 | K06 | 3d378cd + working SoulSilver script, patches, app and renderer edits, staged wrappers and untracked shared inputs | `bash .work/quality/K06/dev.sh clean <private-image>` passed 529/529 C units, DEV=1 on the app and four profiled renderer wrappers, ELF, PRX, EBOOT and two static audits. K05 input manifest matched. sample.sh clean sample01 PPSSPPHeadless 40 captured nine FPS/PERF pairs through 5400 updates and 5 G3HW pairs. Timed stop, return code 0. Synthetic save and ROM hashes stable. | `.work/quality/K06/` README.md, clean/check.log, dist-audit.json, final-profile.log, sample01/sample.txt and windows.tsv. 37 project, 9 generated, 17 game header, 27 SDK source and 12088 SDK header warnings, no new sites vs K05. Logger clipped heap values at 1200 and 5400 updates. Both marked NA. Emulator only. | K07 |
| 2026-12-28 | K07 | 3d378cd + working SoulSilver Makefile, script, frame, romfs and patch edits, staged shared ROM headers and wrappers, untracked shared inputs | `FRAME_DUMP_CFLAGS=-DNO_ROM_CACHE bash .work/quality/K07/dev.sh uncached <private-image>` passed DEV=1, 529/529 C units, ELF, PRX, EBOOT and both static audits. Only cache flag changed from K06. Real SoulSilver adapter matched 115215 bytes in seven reads normally and with ASan/UBSan, leaks off. Zero read statistics. GCC analyzer passed. Diagnostic link confirmed three zero stores. PPSSPP verified the header and archive offsets, six overlay loads, 18 FPS/PERF pairs through 10800 updates. | `.work/quality/K07/` README.md, probe.log, uncached/check.log, static.log, dist-audit.json, smoke.log and sample01/windows.tsv. Timed 40 s stop, synthetic save. Unused host field parameter. 37 project, 9 generated, 17 game header, 27 SDK source and 12088 SDK header warnings, no new PSP sites. Truncated heap readings marked NA. Emulator only. | K08 |
| 2026-12-28 | K08 | 3d378cd + working SoulSilver script, Makefile, frame and shared renderer edits, staged wrappers and untracked shared flag and logging inputs | `bash .work/quality/K08/dev.sh transition <private-copy>` then `bash .work/quality/K08/switch.sh transition` passed DEV=1 to default DEV=0 in place. Six stamps and 520/529 game units retained, nine planned rebuilds. All 74 app and renderer objects matched K05 in release and K06 in development. Release dropped 44 DEV-only symbol names and all sampled profile markers. Both ELF, PRX and EBOOT sets matched clean controls byte for byte. | `.work/quality/K08/` README.md, transition/confirmed.log, confirmed/objects.tsv, confirmed/dev-only.txt, release-check.log and both dist-audit.json files. Two loader audits per phase passed. One project, 6 game header and 4370 SDK header warnings in the switch. No new sites. Static checks only. | T01 |
| 2026-12-28 | T01 | 3d378cd + staged shared ROM headers, edited cache and read paths in both adapters, staged host fixtures with local edits and working host runner | `bash .work/quality/T01/host.sh boundary02` passed Platinum and SoulSilver cached adapters. 13 requests per general and field cache run. Exact bytes and guards, absolute handle positions, logical EOF, short last ROM block and repeated zero-byte EOF passed normally and under ASan/UBSan. Strict GCC analyzer clean. Six negative controls caught. `bash tests/host.sh` passed 34 normal, 34 sanitized with leak detection off and 8 analyzer checks. | `.work/quality/T01/` README.md, boundary.c, boundary02.log, boundary02/*/*/run.log, verified.log, host.log, sanitize.log and analyze.log. Synthetic host streams and platform stubs. No game files or PSP run. | T02 |
| 2026-12-28 | T02 | 3d378cd + staged and edited shared ROM headers and cache fixture, edited adapters and host runner, untracked shared log header | Reproduced an old stream read on a second failed resume request. Commit the resume generation only after a complete cache fill. `bash .work/quality/T02/fault.sh inject02` passed both cached adapters and the basic Platinum path. Confirmed 4-byte and 3-byte prefixes, -1 without progress, cursor and async status, bounded attempts, no poisoned hits and recovery. `bash tests/host.sh` passed 34 normal, 34 ASan/UBSan (leaks off) and 8 analyzer checks. T01 rerun passed. | `.work/quality/T02/` README.md, regression/old.log, fixed/, inject02.log, cache-only.diff and fixture-only.diff. Isolated PPSSPP boot and smoke passed with fresh romfs.o, both PBP audits and screenshots. Physical suspend untested. | T03 |

- 2026-12-28 · 3d378cd plus local edits · Planning only. Replaced the active queue with 16 incremental tasks across eight packages. Preserved the original backlog. No builds or tests run. Next Q1a.

- 2026-12-28 · Q1a · 3d378cd + edited adapters and rom_read.h, staged rom_file.h, staged and modified rom_cache.h, untracked memlog.h. Added local probe and tracker update only. · `bash .work/quality/Q1a/host.sh run02` passed normal, ASan/UBSan (leaks off) and GCC analyzer for both ports. Invalid and closed handles rejected reads, seeks and waits. Sibling bytes and positions matched after close. SoulSilver failed one RomHandle allocation, read a fresh block through the sibling and reopened successfully. · `.work/quality/Q1a/` handles.c, host.sh, run02.log and run02/current.sha256. Host only. · Next Q1b.
- 2026-12-28 · Q1b · 3d378cd + edited adapters and rom_read.h, staged rom_file.h, staged and modified rom_cache.h, untracked memlog.h. Added local probe and tracker update only. · `bash .work/quality/Q1b/host.sh run01` passed normal, ASan/UBSan (leaks off) and GCC analyzer for both ports. One failed field allocation per session, no retries or invalid frees. General cache bytes and offsets matched the fixture across boundaries and EOF. Next session allocated and freed once. · `.work/quality/Q1b/` fallback.c, host.sh, run01.log and run01/current.sha256. Host only. · Next Q2a.

- 2026-12-28 · Q2a · 3d378cd + staged wm.c, wm_queue.h, pdp_transport.h and transport fixture, edited adhoc.h and untracked memlog.h. Added local probe and tracker update only. · `bash .work/quality/Q2a/host.sh run03` passed both game variants with fake PDP and controlled time. Dropped first ACK, one retry at 100 ms, one delivery and two ACKs. Second ACK stopped retries. Silent peer retried 56 times from 500 ms until expiry just past 6 s since last contact. Bound depends on peer silence, no fixed retry count. · `.work/quality/Q2a/` peer.c, host.sh, run03/{platinum.log,silver.log,inputs.sha256}. Host only. · Next Q2b.

- 2026-12-28 · Q2b · 3d378cd + staged wm.c, wm_queue.h, pdp_transport.h and transport fixture, edited adhoc.h and untracked memlog.h. Added local probe and tracker update only. · `bash .work/quality/Q2b/host.sh run01` passed both game variants. Fake peer left during an unacknowledged trade-port send. One send completion and one disconnect, no retry. Restarted once with the same peer and session, rejected stale leave, ACK and data, delivered fresh data once. Both shutdowns released socket and modules and drained callbacks. Queue still empty after 7 simulated seconds. · `.work/quality/Q2b/` restart.c, host.sh, run01/{platinum.log,silver.log,inputs.sha256}. Host WM only. · Next Q3a.

- 2026-12-28 · Q3a · 3d378cd + staged texture cache, reduction header and SoulSilver wrappers, edited g3_backend.cpp, render-gu2d.cpp and lighting.h, staged and modified renderer.mk. Added local probe and tracker update only. · `bash .work/quality/Q3a/host.sh run02` passed normal and ASan/UBSan (leaks off) for both port configurations. Forced snapshot failure with two queued textures and 256 deferred geometry buffers. Three attempts, one simulated GPU sync before reclamation, untextured fallback and successful recovery. All 265 allocations released. List reached 1044480/1048576 bytes, rejected one more byte and preserved prior geometry. · `.work/quality/Q3a/` pressure.cpp, host.sh, run02/*.log and run02/inputs.sha256. Host GU stubs only. · Next Q3b.

- 2026-12-28 · Q4a / PT01 · 3d378cd + current working tree, isolated DEV=0 build, review log edits only. `bash .work/quality/Q4a/release.sh run01` and `bash .work/quality/Q4a/replay.sh` passed. Headless PPSSPP reached map 220, script 4 and overlay 100, then exited cleanly at frame 20000. Emulator log spans 60.623 s to kernel shutdown. No per-frame timings. Portal and blended rings visible, `tests/checkpoint.py` reported 0.000% changed against p0 in the portal region. G03 remains open for camera tilt and particles through the transition. Release restored. · `.work/quality/Q4a/run01/source/.work/tests/spear-pillar.{png,log}` for Q6a, `.work/quality/Q4a/` for build, replay and comparison logs. · Next Q5a.

- 2026-12-28 · Q5a / SS16 · 3d378cd + working tree, review log edits only. K05 release inputs matched except the staged and edited shared rom_cache.h. Refreshed the header and rebuilt romfs.o in a private copy. `bash .work/quality/Q5a/run.sh run01 <private-image>` passed DEV=0 Geonet in PPSSPP. Map 207, overlay 69, globe texture reduced from 1024×512 to 512×256, fade calls on entry and return, clean bounded exit. ROM, source fixture and marker preserved. Emulator startup to kernel shutdown took 34.741 s. No per-frame timings. Final globe and lobby matched the earlier recheck capture (0.000% changed by tests/checkpoint.py, GU peak 195856/1048576 bytes). G10 remains open for visual inspection of windows and fades during the transition. · `.work/quality/Q5a/run01/tests/geonet.{png,log}` for Q6b, `.work/quality/Q5a/` for commands, hashes and comparison. · Next Q6a.

- 2026-12-28 · Q6a / V02 · 3d378cd + Q4a-matched working sources and tests, review log edits only. `bash .work/quality/Q6a/run.sh` run03 passed `--verify-renderer --only spear-pillar` in an isolated Q4a copy. Earlier setup attempts stopped before replay. `bash .work/quality/Q6a/check.sh` confirmed reported coverage of 17,600,000 decoder, 3,500,375 pure decoder, 500,000 display-list cache and 700,000 texture checks with no mismatch reports. Clean bounded exit, portal region 0.000% changed versus Q4a, GU list peak 427328/1048576 bytes. Emulator wall time 115.462 s versus Q4a 60.623 s. The release map, flags, keyboard and packaged EBOOT passed restoration checks. V01 remains open for runner-wide enforcement of verifier coverage. · `.work/quality/Q6a/run03/source/.work/tests/`, `.work/quality/Q6a/check.log`. · Next Q6b.

- 2026-12-28 · Q6b / V03 · 3d378cd + Q5a-matched build and replay inputs, review log edits only. `bash .work/quality/Q6b/run.sh run01 <private-image>` passed Geonet with the test runner's verification archive in an isolated copy. `bash .work/quality/Q6b/check.sh` confirmed reported coverage of 8,200,000 decoder, 2,697,986 pure decoder, 390,000 display-list cache and 300,000 texture checks with no mismatch reports. Globe texture reduced from 1024×512 to 512×256, clean bounded exit, and final frame 0.000% changed from Q5a. GU list peak 199476/1048576 bytes. Emulator wall time 57.491 s versus Q5a 34.741 s. Release relink used libss-render.a and passed the flag and loader checks. Original K05 package checksums passed. V01 remains open for automatic coverage enforcement in the runner. · `.work/quality/Q6b/run01/tests/`, `.work/quality/Q6b/check.log`. · Next Q6c.

- 2026-12-28 · Q6c · 3d378cd + current review notes. Parsed PPSSPP timestamps from thread manager initialization to kernel shutdown for Q4a, Q5a, Q6a and Q6b. Spear Pillar took 60.623 s normally and 115.462 s with verification (+54.839 s, 90.5%). Geonet took 34.741 s normally and 57.491 s with verification (+22.750 s, 65.5%). Spear Pillar had the largest observed verification-run difference. One replay pair per scene. No game timing lines in any log, so the largest gameplay slowdown, frame latency percentiles and worst frame, and matched cache hit rates and costs remain unmeasured. M06 and M07 remain open. · `.work/quality/Q6c/timing.txt` records source logs and hashes. · Next Q7a.

- 2026-12-28 · Q7a / L09 · 3d378cd + staged, unstaged and untracked candidate inputs. Froze 1,566 files in `.work/quality/Q7a/candidate/` with SHA-256 and file modes. Excluded the mutable review tracker. Live and snapshot hashes matched after the checks, including all five SoulSilver fixtures. HEAD, staged, unstaged and untracked whitespace checks passed. GCC/G++ 16.2.1 `bash tests/host.sh` passed 34 checks, including C and C++ memory-log formatting. `CC=/usr/bin/gcc bash tests/host.sh --analyze` passed all eight GCC analyzer units. Neither run emitted warnings or errors. Sanitizers and clean release builds are queued under Q7b–d. · `.work/quality/Q7a/` manifests and logs. · Next Q7b.

- 2026-12-28 · Q7b · 3d378cd + frozen Q7a candidate, review log edits only. Plain GCC could not link the system libasan path. Reused the H08 GCC/G++ 16.2.1 wrappers and local sanitizer libraries, recorded their hashes, and ran `bash tests/host.sh --sanitize` on the Q7a snapshot. LeakSanitizer failed at startup with its ptrace hint. With `ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1`, all 34 checks passed with no ASan or UBSan diagnostics. Pass list matched Q7a. All 1,566 live and snapshot input hashes still matched, including all five save fixtures. Leak detection remains unverified. · `.work/quality/Q7b/` logs and toolchain hashes. · Next Q7c.

- 2026-12-28 · Q7c · 3d378cd + frozen Q7a candidate, review log edits only. `bash .work/quality/Q7c/release.sh clean` compiled 1023/1023 Platinum overlays and linked DEV=0 ELF, PRX and EBOOT. Reused K01 strict syntax and object procedure with PSP GCC 15.2.0 and verified identical renderer member payloads. Verified all 95 selected staged inputs, full candidate hashes, release flags, keyboard isolation, link map and byte equality of the PRX and packaged DATA.PSP. Independent loader audit passed with 346 sections, 30,079,928 load bytes and both exports. Warning delta against K01 was zero, with 25 project, 60 generated and 7,615 SDK header warnings in the release logs. The previously recorded matrix copy and generated fallthrough diagnostics remain open. The first post-build verifier attempt hit a Python module naming collision. Renamed the local report helper and reran verification successfully. · `.work/quality/Q7c/` build, strict, warning and package evidence. · Next Q7d.

- 2026-12-28 · Q7d · 3d378cd + frozen Q7a candidate, review log edits only. `bash .work/quality/Q7d/release.sh release <private-image>` compiled 529/529 SoulSilver game units and the overworld translation, then linked DEV=0 ELF, PRX and EBOOT. `strict.sh release` passed strict syntax and four wrapper compilations. `check.sh` confirmed 1,014 staged inputs, candidate hashes, matching renderer payloads, release flags and keyboard isolation, and exact PRX bytes in the packaged DATA.PSP. Independent loader audit passed with 247 sections, 31,160,372 load bytes and both exports. Zero warning delta versus K05 across release and strict runs. Release counts were 37 project, 9 generated, 17 game header, 27 SDK source and 12,088 SDK header warnings. · `.work/quality/Q7d/` build, warning and package evidence. · Next Q8a.

- 2026-12-28 · Q8a · 3d378cd + unchanged Q7a candidate, review log edits only. Rechecked the live candidate SHA-256 manifest and ran `git diff --check HEAD`. Recorded host, PPSSPP and clean release evidence by port, physical PSP limits, existing diagnostics and deferred checks. Closeout recorded. Release sign-off remains open on Q3b. · Closeout above and `.work/quality/Q7a/inputs.sha256`. · Stop at Q8a.

## Evidence so far

- Phases 1 and 2 have fixes, host coverage and CI configuration. H01 passed 32 normal checks. H02 passed 32 ASan/UBSan checks with leak detection disabled. LeakSanitizer could not attach to threads in this environment. H03 passed all 8 GCC analyzer checks with no diagnostics. H04 verified all three workflow commands locally. Hosted CI remains unverified. The save fixture checksum was unchanged.
- Phase 3 has shared ROM rules, wireless state and transport changes, renderer and cache separation, renamed directories and Makefile changes. Integration verification remains open. The earlier 19 Platinum and 40 SoulSilver passes predate this refactor.
- Platinum passed 19 replays after the main refactor. Instrumented Oreburgh and Underground also passed. Day/night differences affected screenshot comparisons. Scripted Platinum input now fixes the clock at noon on 2026-12-27. The full run after this change was stopped. Boot alone passed and does not use scripted input.
- SoulSilver needed pspsysmem.h before the shared cache. The corrected staged romfs.o, app link and loader audit passed. S01 packaging and S02 smoke passed. Remaining SoulSilver replays are pending. No background runs remain.
- Phase 4 has comparison tooling and synthetic tests. Phase 5 has shared build rules and obsolete code removal. Both phases remain open.

## Local evidence

Ignored scratch paths may disappear after cleaning. Keep them until the related packages finish. The working tree is authoritative. Snapshots predate some changes and should never overwrite it.

- .work/quality/{host,analyze,san}.log and .work/quality/results/summary.txt
- .work/quality/vplatinum/tests and .work/quality/{romfs-fix.log,link-fix.log,ss-link-audit.json}
- .work/quality/group.sh and .work/quality/time.sh are local replay helpers. Refresh staged sources and check toolchain paths first. No ROM, save or game screenshot belongs in Git.
