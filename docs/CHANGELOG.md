# Change Log

Every meaningful implementation change must be recorded here. Add the date,
what changed, why it changed, files affected, tests performed, and any known
limitations. This log is meant to make the project resumable after a long gap.

## 2026-12-31 — Someone to talk to (optional assistant)

### What changed

- Chat window: from the tray, by double-clicking him, or with Ctrl+Alt+Space. Off
  until the user chooses who answers: Claude with their own API key, or a model
  on the same computer (Ollama, LM Studio). Answers are shown as plain text.
- Speaking: whisper.cpp turns speech into text on the computer. The recogniser is
  in the installer; its 60 MB model is downloaded on request and checked. The
  text waits in the input field. Answers can be read aloud by the Windows voice.
- He can wave, read, relax, check the time or sleep when asked. Remembering
  something asks first. Opening a few Windows programs or a web page is a separate
  setting and asks every time.
- Text files up to 200 KB can be shared by picking them.
- What he remembers can be read and deleted in the assistant settings. The API key
  is in the Windows Credential Manager; the uninstaller offers to remove both.
- `PRIVACY.md`, the welcome window and the README say when something is sent.

### Why

Roadmap step "Post-1.0 — Optional assistant". Built before 1.0 at the owner's
request; the open checks for 1.0 remain.

### Validation performed

- New `AssistantTests` (stand-in servers for both kinds of model, permissions,
  memory, stopping, errors) and `VoiceInputTests`; key storage is covered in
  `DesktopIntegrationTests`.
- The real chat window was used against a stand-in local model: asking, a robot
  action, permission to remember, stopping an answer, the memory list.
- A generated 5.5-second sentence was recognised word for word in 1.3 seconds.
  The microphone records and the Windows voice speaks.
- The packaged portable copy was used for: storing a key, a refused (fake) key at
  the real Claude server, the microphone button, opening Notepad after permission,
  sharing a file and double-clicking him. Install, upgrade and uninstall pass.
- All nine test programs pass with MSVC Release, MSVC Debug and GCC.
- Idle with the assistant off: 0.36% to 0.57% CPU and 53 MB, as before.

### Known limitations

- Not tried with a real API key or a real local model.
- Not tried with a person speaking into the microphone.
- Speech recognition needs a processor with AVX2 (2013 or later).

---

## 2026-12-31 — Something people can install (milestone 1.0 begins)

### What changed

- Installer for the current user, without an administrator password, and a
  portable zip. `scripts/package.ps1` makes both, with the Qt and C++ runtime
  files included. The uninstaller asks before deleting settings.
- He can start with Windows. Off by default; in the welcome window and the
  settings. The setting also shows when he was switched off in the Task Manager.
- Only one companion runs at a time. A second start opens the settings of the
  first. New options `--quit` and `--autostart`.
- Welcome window at the first start; "About and privacy" and "Check for updates"
  in the tray menu. The latter opens the browser; the app never connects.
- New: `PRIVACY.md`, `RELEASING.md`, GPL-3.0 licence, icon and version details.
- GitHub workflows: tests for every pull request, and a draft release with the
  installer for every version tag.
- Personal names and folder paths were removed from the repository. Settings and
  logs are now stored under `JCDWHIZ`; a copy built earlier starts afresh unless
  its registry key is copied. A check in the workflow keeps folder paths out.
- Version 0.9.0. It is set only in `CMakeLists.txt`.
- Fixed: four test programs checked almost nothing in optimised builds, because
  `assert` is removed there. The `start.bat` default was affected.

### Why

The repository is public, so others should be able to use him without building
him, and without the owner's details being in it.

### Validation performed

- All seven test programs pass in the Release build with their checks active. New
  `DesktopIntegrationTests` covers start with Windows and the single instance.
- Installed on the development computer without the Qt tools on the path: first
  start, second start, automatic start, `--quit`, installing over a running copy
  and uninstalling, settings kept.
- The freshly built, packaged Release was not blocked by the antivirus program.
- Release with the idle clip pinned: 0.45% CPU and 52 MB on average over three
  13-second samples.

### Known limitations

- Not signed, so Windows and antivirus programs may warn.
- The GitHub workflows have not run yet.
- The open checks in section 13 of the blueprint remain.

---

## 2026-12-31 — Reading a book the right way round

### What changed

- The book leans back in his hands, so its pages face his eyes. It used to lean
  towards him, which pointed them at his belly.
- A real sheet turns: his hand lifts the free edge, the sheet bends, passes the
  middle and falls by itself. Two bones (`Page`, `PageTip`) and two channels
  (`PageRoot`, `PageEdge`) drive it. The hand goes around the book, not through.
- He sits turned a little further away, so the open pages and the turn can be seen.

### Why

The user noticed that the book faced his belly and that the page turning looked
wrong.

### Validation performed

- A new test checks that the pages face his eyes and that every sheet turns on
  his side, one way, and lands. It fails with the old tilt.
- All six test programs pass in Debug. The Debug and MSYS2 builds complete.
- Filmed in the running application, from sitting down to a turned page.

---

## 2026-12-30 — Less processor time while idle

### What changed

- `RedrawGate` draws a new frame only when something would be more than 0.3
  pixels away from where the last drawn frame shows it. Movement is measured
  against the frame on screen, so small steps are never lost.
- Calm movement is updated 24 times a second instead of 30. Quick movement
  keeps 60 and sleep keeps 12.
- `start.bat` and `start.ps1` use the optimised MSYS2 build when its tools are
  installed and fall back to MSVC Debug. `-Preset` and `-Release` still decide.
- Fixed: started without extra arguments, they built and tested the application
  but then failed to open it. Their tests now run in parallel.

### Why

He runs all day, and nearly all of his processor time went into drawing frames
that looked the same as the one before.

### Validation performed

- A new test plays every clip and checks that skipped frames stay within the
  tolerance, that blinks and glow changes are drawn, and that idling rests.
- All six test programs pass in Debug. The Debug and MSYS2 builds complete.
- Filmed in the running application; he still blinks, turns and looks around.
- Old and new version side by side while idle: 2.01% to 1.42% and 2.99% to
  1.84%. See `PERFORMANCE_BASELINE.md`.

### Known limitations

- The idle target of 1% is only about met: by an optimised build, on a quiet
  machine. The Debug build used 1.4 to 2.2 times as much processor time.
- Sleep is unchanged; the drifting letters need every frame.

---

## 2026-12-30 — Company while typing, and room for notifications

### What changed

- While the user types he looks over at where they are writing every 20 to 45
  seconds. After one or two looks he gives a thumbs up. He stays seated with his
  laptop, or standing, as he was.
- Half of his idle glances now go to the mouse pointer.
- A notification banner that would cover him makes him hop aside, look at it,
  and hop back about 3 seconds after it is gone. His saved place is kept.
- He turns to where the banner really is instead of always to the right.
- `SystemSignals` reports the banner's rectangle and the writing place. That is
  the system text cursor when the program in front has one, otherwise the
  pointer, otherwise the middle of the window. It is read only while he looks.
- New: `core/HopTravel`, `stepAside()`, clips `look`, `thumbsup` and `hops`.

### Why

The user liked his laptop and asked him to notice where they type and to
encourage them, and asked what happens when he stands where banners appear.

### Validation performed

- All six test programs pass in Debug; new checks cover how often he looks and
  approves, quiet mode, making way, and the added clips.
- Filmed on the real desktop with a simulated banner rectangle: hop aside, look,
  return. The simulation was a temporary patch and is not in the code.
- Filmed in the running application with simulated key presses: two looks, then
  a thumbs up, all without leaving his chair.
- That run also showed the first look coming too early when the user is already
  typing at launch; fixed, with a test.
- The Debug and MSYS2 builds complete without warnings.
- CPU of the Debug application with the idle clip pinned: 1.89%, 76 MB (1.76%,
  77 MB before). Pinning skips the banner check, so that was not included.

### Known limitations

- Recognising a real banner is still unconfirmed; none appeared while watching.
- Idle CPU is still above the 1% target.
- Browsers and many editors do not report their text cursor, so there he looks
  at the pointer or the window instead.
- In quiet mode, full-screen apps and sleep he stays put. Windows is expected to
  draw banners above him, but that has not been confirmed with a real one.
- Avast was seen opening a freshly built executable in its sandbox, which can
  delay or interrupt the first launch after a build.

---

## 2026-12-30 — Smaller, grounded, and alive (milestones 0.4 and 0.5)

### What changed

- He is 140 pixels tall by default instead of 250. Tiny, small, medium and
  large are in the tray menu and settings.
- He stands on the taskbar. Picking him up makes him dangle and swing; letting
  go makes him hop, somersault into a superhero landing, or open a parachute,
  depending on the height. A sideways flick throws him.
- Clicks in the empty part of his window now reach what is behind it.
- Props: armchair, book, laptop, bed with blanket, wrist watch, parachute.
- New behaviour: reading, relaxing, typing along, checking the time, and
  reactions to notifications, the charger and a low battery. Each has a
  duration range, cooldown and weight in `ActionCatalog.h`; events are merged
  and expire.
- The first start of a day begins in bed: wake, stretch, check the time, wave.
- Settings window (also `--settings`): size, bedtime, quiet mode, reactions,
  app awareness and ignored programs, with the active privacy level shown there
  and in the tray tooltip. Bedtime defaults to 10 minutes instead of 60 seconds.
- App awareness (privacy level 1) is off by default.
- Mesh format RBM2 adds draw ranges so that absent props are not drawn.
- Fixed a knee that could flip while kneeling, and a hard stop in the antenna.

### Why

The user found him too big and wanted him to live at the bottom of the screen
and to react to what happens on the computer.

### Validation performed

- All six test programs pass in Debug. The new `BehaviorRoutineTests` covers
  routines, cooldowns, events, typing inference, power, privacy lists and
  falls. `RobotAnimatorTests` covers every new clip, being caught in mid-air
  included.
- On the real desktop, with a scripted mouse: morning routine, a drop from 420
  pixels (parachute) and from 170 (somersault), clicks falling through beside
  him and not on him.
- The typing reaction started in the running app from harmless F15 presses.

### Known limitations

- Not seen live: notification, charger and low-battery reactions. The test
  notifications reached the action centre, but Windows showed no banner.
- The Release application is still blocked by the antivirus quarantine below.
- Idle and sleeping CPU are closer to, but still above, their targets.
- Lock/unlock, multiple monitors and 125%/150% scaling remain unchecked.

---

## 2026-12-30 — New production character with continuous motion

### What changed

- Replaced the default sprite renderer with a real-time 3D character modelled
  on `robot-six-poses.png`: `RobotItem`, a `QQuickRhiItem` with its own toon
  shading, ink outlines, painted panel lines and a parametric face. It works in
  the normal MSVC Qt kit, so `start.bat` now shows it.
- Added `RobotAnimator` and `RobotRig` (plain C++, no Qt). Clips are authored
  as key poses. When the motion changes, the on-screen position and velocity of
  every joint are carried over and released through a spring, so any clip can
  interrupt any other without a pop.
- Added real lie-down and get-up sequences, planted feet and hands (inverse
  kinematics), idle glances, blinks, breathing, and a springy antenna.
- Lengthened the greeting to 3.4 s and waking to 4.7 s so both can finish.
- Fixed jittery dragging by following the cursor in screen space. Removed the
  state label that was drawn under the character.
- Added `RobotAnimatorTests`, the `RobotPreview` tool, `build_mesh.py` and
  `bake-shaders.ps1`.
- `--renderer 3d` is the new default. `2d` and `placeholder` still work.
- Removed the Quick 3D proof: its GLB, generator, previews, generated meshes,
  import script, renderer and CMake option. It remains in git history.
- The minimum Qt version is now 6.7.

### Why

Poses were assigned instantly on a 15 FPS timer, the earlier model did not
resemble the reference, and it needed a separate toolchain.

### Validation performed

- All five test programs pass in Debug. The new one plays 720 random clip
  interruptions and fails if any joint jumps or jerks between frames.
- Captured the running Debug app on the desktop: transparent, visible in 0.8 s.
- Measurements are in `PERFORMANCE_BASELINE.md`.

### Known limitations

- Avast quarantined the Release `DesktopCompanion.exe` as `Win64:Evo-gen [Trj]`,
  a generic heuristic. The Debug build was accepted. Release has therefore not
  been run; signing the binaries is planned for Milestone 1.0.
- Idle and sleeping CPU are above their targets.
- Dragging, lock/unlock, multiple monitors and 125%/150% scaling have not been
  checked by hand with the new character.

---

## 2026-11-19 — Robot appearance revised toward the supplied pose reference

### What changed

- Reshaped the procedural 3D source into a larger rounded helmet with a wider
  face opening, pale crown plate, brighter cyan brows, and deeper ear cups.
- Added individual fingers and thumbs, dark upper arms with pale forearms,
  segmented hip armor, and dark boots with pale toe caps.
- Kept the existing bone names, facial morph targets, and ten animation clips;
  regenerated the GLB, pose and face previews, and offline Qt Quick 3D meshes.
- Made `build_robot.py` write its outputs beside the script so the source asset
  can be regenerated from this repository on Windows.

### Validation performed

- Inspected the regenerated front, side, back, and nine pose previews against
  the supplied character sheet.
- Regenerated the Qt component through `import-3d-asset.ps1` and built the
  `msys2-ucrt64-3d` target.
- All four `msys2-ucrt64-3d` CTest targets passed.

### Known limitations

- The 3D model approximates the illustrated reference; fine painted shell
  lines and the exact sleeping pose are not yet represented in geometry.
- The desktop 3D renderer still follows its existing limited semantic pose
  controller, so the additional GLB clips are available in the asset but are
  not all played by the app.

---

## 2026-11-19 — Updated robot asset integrated through an offline pipeline

### What changed

- Audited the revised GLB, including its rig, 9,256-triangle geometry, ten
  embedded animation tracks, three eye morphs, and five mouth expressions.
- Replaced runtime GLB/Assimp loading with a generated Qt Quick 3D component,
  meshes, and textures. The source GLB remains untouched in `assets/3d`.
- Added `scripts/import-3d-asset.ps1` to rerun Qt Balsam, remove all generated
  auto-running timelines, expose the joints and facial models used by the
  semantic controller, and cap runtime textures at 512 pixels.
- Updated the semantic poses for the revised left-arm wave and the new facial
  morph ordering, and stopped rewriting static joints every animation tick.
- Removed the runtime dependency on Qt Quick 3D AssetUtils and Assimp.

### Validation performed

- Reconfigured and built both `msys2-ucrt64-3d` and `windows-debug`.
- All four automated test targets passed in both builds.
- Forced launches of neutral, idle, wave, drowsy, sleep, and wake each remained
  running without QML or runtime errors.
- The final 20-second 3D samples measured 2.453% CPU / 133.73 MB working set
  for idle, 3.103% / 135.19 MB for wave, and 1.176% / 134.85 MB for sleep.

### Known limitations

- The optional 3D proof still exceeds the current production targets of less
  than 1% idle CPU and less than 100 MB working set. The 2D renderer therefore
  remains the default and the production format decision remains open.
- Human visual review is still required for the revised model's framing,
  transparency, mouth readability, and all six semantic poses.

---

## 2026-11-17 — Rigged GLB character integrated

### What changed

- Replaced the primitive Quick 3D robot with the supplied
  `assets/3d/desk_companion_robot.glb` through Qt's `RuntimeLoader`.
- Embedded the GLB in the application resource bundle and linked the
  Quick3D AssetUtils module only in the dedicated 3D build.
- Mapped neutral, idle, wave, drowsy, sleep, and wake clips to the imported
  rig, eye bones, and four mouth morph targets.
- Corrected initial QML window placement to use the documented attached
  `Screen` properties.
- Installed the matching UCRT64 Quick Timeline and Assimp runtime packages
  required by Qt's GLB importer.

### Validation performed

- Reconfigured and built the `msys2-ucrt64-3d` preset successfully.
- All four automated test targets passed.
- A forced-diagnostics wave launch remained running for seven seconds and
  logged `Desktop Companion 3D asset loaded` without QML warnings.

### Known limitations

- The imported character still needs human visual review for framing, pose
  quality, transparency, and mouth readability.
- Runtime performance measurements for idle, wave, and sleep remain pending.

---

## 2026-11-17 — Local Qt Quick 3D proof added

### What changed

- Added `Character3DPrototype.qml` low-poly robot proof behind the stable
  renderer boundary, with transparent rendering and semantic poses.
- Added the optional `DESKTOP_COMPANION_ENABLE_3D` CMake path and separate
  `msys2-ucrt64-3d` preset for the local MSYS2/UCRT64 Qt Quick 3D installation.
- Added matching test and launch support so the UCRT64 build receives its Qt
  DLL, QML, and plugin paths.

### Why

The MSVC Qt 6.8.2 installation has no Quick 3D module. The local MSYS2/UCRT64
Qt 6.12 package provides it, but cannot be mixed with the MSVC application.
Keeping the builds separate preserves the working 2D product while enabling a
local 3D comparison.

### Validation performed

- Configured and built `msys2-ucrt64-3d` successfully.
- All four behavior/reliability unit-test targets passed with the UCRT64 Qt
  runtime on `PATH`.
- A five-second 3D wave smoke test ran without QML or runtime errors.

### Next step

Measure idle, wave, and sleep using the same 20-second sampler, then choose
whether the production companion should use the 2D sprite path or 3D.

---

## 2026-11-16 — Controlled renderer and clip benchmarks added

### What changed

- Added `--renderer` for selecting the 2D proof or procedural placeholder at
  launch.
- Added `--benchmark-clip` for pinning a semantic clip and stopping the normal
  behavior timer during a performance sample.
- Extended the sampler output with scenario and renderer metadata.
- Added launch-argument forwarding to `start-project.ps1`.

### Why

Wave and sleep measurements must not depend on manual tray timing or an active
behavior transition. The benchmark path keeps the product behavior unchanged in
normal launches while making renderer comparisons repeatable.

### Files affected

- `src/main.cpp`
- `src/app/CompanionController.*`
- `qml/components/CharacterView.qml`
- `scripts/start-project.ps1`
- `scripts/measure-performance.ps1`
- `docs/PERFORMANCE_BASELINE.md`
- `docs/CHANGELOG.md`

### Validation performed

- Debug and Release builds completed successfully on Windows.
- `BehaviorEngineTests`, `AnimationControllerTests`,
  `WindowPlacementPolicyTests`, and `ReliabilityTests` passed in Debug.
- A 20.600-second pinned 2D wave sample measured 0.000% average CPU, 57.70 MB
  working set, and 36.82 MB private memory.
- A 20.531-second pinned 2D sleep sample measured 0.019% average CPU, 57.75 MB
  working set, and 37.06 MB private memory.

### Known limitations

- Visual inspection of the transparent desktop window still requires a person
  on the target Windows desktop.

---

## 2026-11-16 — 2D character proof and repeatable performance sampler added

### What changed

- Added a transparent six-pose 2D robot sprite sheet for neutral, idle, wave,
  drowsy, sleep, and wake states.
- Added `Character2DPrototype.qml`, which maps the existing semantic clip names
  to the correct sprite-sheet cell and limits idle updates to 15 FPS.
- Changed `CharacterView.qml` to load the 2D proof by default while preserving
  the procedural placeholder as a selectable fallback.
- Added `scripts/measure-performance.ps1` to collect normalized CPU, working
  set, and private-memory samples from a running process.

### Why

The project can now exercise the final animation contract with actual bitmap
art and repeat the same measurement procedure for 2D and future 3D renderers.

### Files affected

- `CMakeLists.txt`
- `assets/character/2d/robot-six-poses.png`
- `qml/components/CharacterView.qml`
- `qml/components/Character2DPrototype.qml`
- `scripts/measure-performance.ps1`
- `docs/PERFORMANCE_BASELINE.md`
- `README.md`
- `docs/CHANGELOG.md`

### Validation performed

- Sprite sheet alpha was checked at five canvas locations; all sampled
  background pixels had zero alpha.
- Debug and Release builds completed successfully on Windows.
- `BehaviorEngineTests`, `AnimationControllerTests`,
  `WindowPlacementPolicyTests`, and `ReliabilityTests` passed in Debug.
- The bundled sprite resource path was verified in the Release Qt resource
  manifest.
- A 20.572-second Release idle sample measured 0.968% average CPU, 65.68 MB
  working set, and 38.45 MB private memory.

### Known limitations

- The six-pose sprite sheet is a format-evaluation asset, not final character
  artwork or a production animation set.
- The 3D comparison requires the Qt Quick 3D module, which is not installed in
  the current Qt kit; automatic installation is currently blocked by the Qt
  download mirrors' TLS certificate chain.

---

## 2026-11-16 — Character renderer boundary and performance baseline added

### What changed

- Added `CharacterView.qml` as the stable QML boundary between semantic
  animation clips and the selected character renderer.
- Kept `RobotPlaceholder.qml` as the fallback renderer without changing the
  behavior or animation-controller contracts.
- Recorded the first repeatable Release-process CPU and memory baseline.
- Replaced full-refresh idle and sleeping placeholder animations with bounded
  15 FPS idle and 5 FPS sleeping timers for a comparable post-change sample.

### Why

The 2D and 3D character proofs must be comparable without changing behavior
logic or `Main.qml` for each renderer. The baseline also prevents the project
from hiding an expensive idle loop behind more complex character assets.

### Files affected

- `CMakeLists.txt`
- `qml/Main.qml`
- `qml/components/CharacterView.qml`
- `qml/components/RobotPlaceholder.qml`
- `docs/PERFORMANCE_BASELINE.md`
- `docs/PROJECT_BLUEPRINT.md`
- `docs/CHANGELOG.md`

### Validation performed

- Debug and Release builds completed successfully on Windows.
- `BehaviorEngineTests`, `AnimationControllerTests`,
  `WindowPlacementPolicyTests`, and `ReliabilityTests` passed in Debug.
- The rebuilt Release application launched and remained responsive.
- Two pre-change idle samples measured approximately 62.8 MB working set.
- A post-change 20-second idle sample measured 0.332% average CPU, 54.48 MB
  working set, and 34.05 MB private memory.

### Known limitations

- Wave and sleeping resource use still need dedicated measurements; the new
  idle result must be preserved by both character-format proofs.
- Transparency, tray interaction, DPI, and multi-monitor behavior still require
  human visual confirmation because the transparent tool window is not exposed
  through the available Windows UI Automation surface.

---

## 2026-11-16 — Animation-controller foundation added

### What changed

- Added a platform-independent animation controller with clip priorities,
  interruption rules, explicit force transitions, and fallback clips.
- Added semantic `Neutral`, `Idle`, `Wave`, `Drowsy`, `Sleep`, and `Wake`
  clips.
- Extended the behaviour engine with `Drowsy` and `Waking` states, including
  drowsy-before-sleep and wake-before-greeting transitions.
- Routed the QML placeholder through the controller rather than directly
  treating behaviour-state names as animation decisions.
- Added deterministic animation-controller coverage.

### Why

The final robot must not make behaviour decisions inside QML. Establishing the
clip-selection boundary first allows the project to compare 2D and 3D asset
formats without rewriting its behaviour logic.

### Files affected

- `CMakeLists.txt`
- `src/animation/AnimationClip.h`
- `src/animation/AnimationController.*`
- `src/behavior/BehaviorEngine.*`
- `src/behavior/CompanionState.h`
- `src/app/CompanionController.*`
- `qml/Main.qml`
- `qml/components/RobotPlaceholder.qml`
- `tests/AnimationControllerTests.cpp`
- `tests/BehaviorEngineTests.cpp`
- `README.md`
- `docs/PROJECT_BLUEPRINT.md`

### Validation performed

- Release build completed successfully on Windows.
- Release `BehaviorEngineTests`, `AnimationControllerTests`,
  `WindowPlacementPolicyTests`, and `ReliabilityTests` passed.

### Known limitations

- Current clips animate the procedural placeholder; there is no final 2D or 3D
  character asset, blend tree, or measured asset-format comparison yet.

---

## 2026-11-15 — Local logging and session recovery added

### What changed

- Added a bounded local JSON-line logger with file rotation and a privacy filter
  that excludes sensitive detail keys, nested content, and long strings.
- Added lifecycle, behavior transition, command, pause, click-through, display
  availability, and placement-recovery events.
- Added a Qt message handler that records message severity and category without
  persisting the message body.
- Added an active-session marker that detects an interrupted prior session and
  records local recovery on the next launch.
- Added deterministic tests for detail filtering, rotation, and clean versus
  unclean session handling.

### Why

The companion now has enough native state to require diagnosable failures, but
the product remains local-first and must not collect application or user data.

### Files affected

- `CMakeLists.txt`
- `src/core/StructuredLogger.*`
- `src/core/SessionRecovery.*`
- `src/main.cpp`
- `src/app/CompanionController.*`
- `src/app/WindowPlacementController.*`
- `tests/ReliabilityTests.cpp`
- `README.md`
- `docs/PROJECT_BLUEPRINT.md`

### Validation performed

- Release build completed successfully on Windows.
- Debug and Release `BehaviorEngineTests`, `WindowPlacementPolicyTests`, and
  `ReliabilityTests` passed.

### Known limitations

- A running Debug companion instance locked its executable, so its final
  relink must occur after the instance exits. The Release executable is current.
- Logs and interrupted-session recovery still need a manual filesystem smoke
  test on the target laptop.

---

## 2026-11-15 — Display and session resilience added

### What changed

- Added a platform-neutral window-placement policy with deterministic coverage
  for off-screen positions, negative monitor coordinates, margins, and
  oversized windows.
- Added a Qt window-placement controller that validates restored placement,
  clamps the companion after dragging, and recovers after monitor, work-area,
  or DPI changes.
- Added a cross-platform system-state monitor interface and Windows adapter.
  The adapter observes session lock/unlock and display power availability.
- Added temporary `systemSuspended` and combined `effectivePaused` controller
  state. User pause is preserved and never persisted as a system event.
- Hide the companion and stop behaviour updates while Windows is locked or the
  display is unavailable; recover placement and wave after availability returns
  when the user has not manually paused the companion.

### Why

Saved desktop positions are fragile when monitors, scaling, or taskbars change.
The companion must stay recoverable and must not spend resources animating
behind a lock screen or powered-off display.

### Files affected

- `CMakeLists.txt`
- `src/core/WindowPlacementPolicy.*`
- `src/app/WindowPlacementController.*`
- `src/app/CompanionController.*`
- `src/platform/SystemStateMonitor.*`
- `src/platform/windows/WindowsSystemStateMonitor.*`
- `qml/Main.qml`
- `tests/WindowPlacementPolicyTests.cpp`
- `README.md`
- `docs/PROJECT_BLUEPRINT.md`

### Validation performed

- Debug build completed successfully on Windows.
- `BehaviorEngineTests` and `WindowPlacementPolicyTests` passed.

### Known limitations

- Session, display, DPI, and multi-monitor behavior still require a manual
  Windows smoke test on the target laptop.

---

## 2026-11-15 — Milestone 0.2 shell controls added

### What changed

- Added explicit `Wave`, `Sleep`, and `Wake` commands to the platform-neutral
  behaviour engine.
- Added persisted pause and whole-window click-through controls to the
  QML-facing companion controller.
- Added a native system-tray menu with wave, sleep, wake, pause,
  click-through, and quit actions.
- Switched the application shell to `QApplication` and linked Qt Widgets for
  the tray integration.
- Added intentional click-through mode via `Qt.WindowTransparentForInput`.
- Set Qt policy `QTP0004` to remove the QML module configuration warning.
- Added coverage for manual behaviour commands.

### Why

The companion needs a recoverable control surface before it can safely become
less intrusive. Whole-window click-through is a deliberate first step; exact
silhouette hit testing belongs after the final character geometry exists.

### Files affected

- `CMakeLists.txt`
- `src/main.cpp`
- `src/app/CompanionController.*`
- `src/app/TrayController.*`
- `src/behavior/BehaviorEngine.*`
- `qml/Main.qml`
- `qml/components/RobotPlaceholder.qml`
- `tests/BehaviorEngineTests.cpp`
- `README.md`
- `docs/PROJECT_BLUEPRINT.md`

### Validation performed

- Debug and Release builds completed successfully on Windows.
- `BehaviorEngineTests` passed in both configurations.
- The Debug shell launched with the project Qt runtime setup and exposed native
  windows titled `Desktop Companion`.
- Full tray interaction remains a manual smoke test because the desktop
  automation surface does not enumerate transparent tool windows.

### Known limitations

- Click-through applies to the entire transparent window, not only pixels
  outside the robot silhouette.
- The tray is the recovery control for click-through mode; there is no
  settings window or auto-start support yet.

---

## 2026-11-15 — Automated dependency installer and quick-start launcher added

### What changed

- Added [scripts/install-dependencies.ps1](../scripts/install-dependencies.ps1) and [install-dependencies.bat](../install-dependencies.bat) to automatically verify MSVC, CMake, Ninja, Python, and install Qt 6 (via `aqtinstall`) if missing.
- Added [scripts/start-project.ps1](../scripts/start-project.ps1), [start.ps1](../start.ps1), and [start.bat](../start.bat) to auto-initialize the Visual Studio environment, auto-locate Qt, configure CMake presets, compile, run tests, and launch Desktop Companion from any shell.
- Updated [scripts/configure-windows.ps1](../scripts/configure-windows.ps1) with automatic Qt kit discovery and runtime DLL setup.
- Added `.qt-path` to [.gitignore](../.gitignore).
- Updated [README.md](../README.md) with quick-start usage instructions.

### Why

Building and running the application previously required manually configuring Developer PowerShell for VS 2022, manually installing and finding Qt 6, setting `CMAKE_PREFIX_PATH`, and manually ensuring runtime Qt DLLs were in the path. The automated scripts streamline setup to one-click or single-command operations.

### Files affected

- `scripts/install-dependencies.ps1`
- `install-dependencies.bat`
- `scripts/start-project.ps1`
- `start.ps1`
- `start.bat`
- `scripts/configure-windows.ps1`
- `.gitignore`
- `README.md`
- `docs/CHANGELOG.md`

### Validation performed

- Verified Visual Studio 2026 Community detection and environment initialization via `Launch-VsDevShell.ps1`.
- Verified CMake and Ninja detection from Visual Studio's bundled extensions.
- Verified dry run of `aqtinstall` for Qt 6.8.2 `win64_msvc2022_64`.
- Validated `start.ps1` and `install-dependencies.ps1` execution in PowerShell.

---

## 2026-11-15 — Milestone 0.1 native foundation created

### What changed

- Created a C++20 and Qt 6 project using CMake.
- Added a transparent, frameless, always-on-top Qt Quick window.
- Added a compact procedural placeholder robot in QML.
- Added `Waving`, `Idle`, and `Sleeping` behaviour states.
- Added Windows-wide idle-time detection using `GetLastInputInfo`.
- Added drag-to-move and persisted window coordinates using `QSettings`.
- Added a platform-neutral `BehaviorEngine` and deterministic unit test.
- Added Windows debug/release CMake presets.
- Added a PowerShell helper for Windows configuration, compilation, testing,
  and optional launch.
- Added the detailed project blueprint and setup instructions.

### Why

The first technical risk is not AI. It is reliably hosting an expressive,
transparent character on the Windows desktop without excessive resource use.
The implementation therefore begins with the native window, state machine,
activity signal, and rendering boundary.

### Files affected

All files in the initial repository.

### Validation performed

- The platform-independent behaviour test was compiled with GCC 14.2 using
  C++20 and executed successfully in the development workspace.
- The full Qt application could not be compiled in the development workspace
  because that environment does not include CMake or Qt 6 and is not Windows.
  The first Windows build is therefore a required continuation step.

### Known limitations

- `requestWave()` is a reserved API and does not yet force a transition.
- The transparent rectangular window may intercept clicks in visually empty
  areas. Alpha-aware hit testing is planned for Milestone 0.2.
- The placeholder robot is intentionally simple and is not the final design.
- The idle timeout is fixed at 60 seconds for development.
- Auto-start, tray controls, packaging, and final Qt deployment are not done.
