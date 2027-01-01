# Desktop Companion — Detailed Product and Engineering Blueprint

**Project owner:** JCDWHIZ  
**Initial platform:** Windows 10/11, 64-bit  
**Document status:** Living source of truth  
**Current milestone:** 1.0 — stable desktop pet (in progress, see sections 10 and 13)  
**Last updated:** 31 December 2026

## 1. Purpose of this document

This document is the continuation manual for the entire project. Someone
returning after several months should be able to understand what the product
is, why the technology was chosen, what has already been built, how to run it,
what must be built next, and which constraints must not be broken.

Update this document whenever the product direction, architecture, privacy
model, performance budget, asset format, or roadmap changes. Record individual
code changes in `CHANGELOG.md`. Use this file for durable decisions and the
change log for chronological implementation history.

## 2. Product vision

Desktop Companion is a small robotic character that appears to live along the
bottom edge of the user's laptop screen. It is not primarily a chatbot. Its first
job is to feel present: sleep, wake, wave, look around, sit, read, notice broad
computer activity, and react with restrained gestures.

The intended character is a compact version of the supplied dark navy robot:
large expressive head, cyan eyes, cyan chest light, headphones, antenna,
articulated hands, shorter torso, and shorter legs. The proportions should make
the character readable at roughly 120-220 logical pixels tall.

The product should develop in layers:

1. A lightweight animated desktop pet that works without internet access.
2. A system-aware companion that reacts to safe, broad device signals.
3. A character with routines, preferences, and local memory.
4. An opt-in assistant that can understand explicitly shared content.
5. An opt-in automation agent with visible permissions and confirmations.

Each layer must remain useful without the next layer. Losing an internet
connection must never stop basic animations or system reactions.

## 3. Experience principles

### 3.1 Character first, assistant second

The robot should communicate mostly through motion, gaze, posture, props, and
brief visual reactions. A permanent chat box would turn it into the generic
assistant the project is trying to avoid. Conversation should appear only when
the user calls for it or when a genuinely useful, non-intrusive notification is
available.

### 3.2 Calm rather than distracting

Reactions require cooldowns and probability. Continuous movement, repeated
waves, or reacting to every keystroke would quickly become irritating. Idle
motion should be subtle. Larger actions should be infrequent and interruptible.

### 3.3 Local by default

Animation, activity detection, settings, routines, and basic decisions should
run locally. No basic event should invoke an AI service. Any future network or
AI feature must be separately enabled and clearly identify the data it sends.

### 3.4 Privacy must be visible

There is a major difference between detecting keyboard activity and recording
typed text. The first milestone only reads the time since the last generic
Windows input event. It does not install a keylogger, capture characters, take
screenshots, inspect documents, or read application content.

### 3.5 Performance is a feature

The application may run for an entire workday. Low CPU/GPU wakeups, bounded
memory, instant reactions, and graceful idle behaviour are product
requirements, not later optimisation work.

## 4. Chosen technical direction

### 4.1 Language: C++20

C++ is used for the long-running core, the state/behaviour engine, native
Windows integration, performance-sensitive work, and future plugin interfaces.
It provides close access to operating-system APIs and predictable native
deployment without embedding a browser runtime.

C++ also introduces risks: memory errors, undefined behaviour, longer build
times, and more complex packaging. The design limits those risks by using RAII,
standard containers and smart pointers, small platform adapters, clear thread
ownership, compiler warnings, sanitizers where available, and automated tests.

### 4.2 UI and animation layer: Qt 6 Quick/QML

Qt Quick provides a transparent native window, a retained GPU-accelerated
scene graph, animation primitives, DPI handling, input, image loading, and a
route to Qt Quick 3D. QML keeps visual iteration separate from C++ system code.

This is a deliberate compromise. Pure Win32 plus DirectComposition could
produce a smaller package, but it would require building much more animation,
layout, timing, DPI, asset, accessibility, and settings infrastructure. Electron
would be familiar to a TypeScript developer but embeds Chromium and is heavier
than this always-running companion should be. Qt remains native C++ while
keeping the visual workload practical.

Qt must be dynamically linked for the planned distribution model, and its
licensing requirements must be reviewed before any public or commercial
release. Do not casually switch to static Qt builds.

### 4.3 Build system: CMake

CMake is the canonical build description. Ninja is the preferred local build
backend. Visual Studio's compiler and Windows SDK are used for official Windows
builds. CI will eventually produce clean release packages from a pinned toolchain.

### 4.4 Rendering strategy

Milestone 0.x uses lightweight QML vector primitives and later 2D sprite or
Rive-like assets. The final robot may eventually use either:

- 2D skeletal/vector animation for the lowest continuous cost;
- pre-rendered sprite sequences for predictable appearance and cost; or
- a rigged low-poly 3D model through Qt Quick 3D for flexible poses and props.

The project must not commit to full real-time 3D until the 2D shell is profiled
on the target laptop. The character concept involves chair turns, beds, books,
and body gestures, which favour a rigged 3D source model. A strong option is to
create and animate in Blender, then export selected actions either as glTF for
real-time 3D or as optimised sprite sequences for runtime efficiency.

### 4.5 Windows integration

The initial activity signal uses `GetLastInputInfo`, which returns elapsed time
since general system input. Future Windows adapters may use documented APIs for
power state, session lock/unlock, battery status, display topology, foreground
process name, and auto-start registration. Native integrations must live under
`src/platform/windows`, behind small platform-neutral interfaces.

Do not place Windows API calls directly in QML or the behaviour engine.

## 5. Architecture

The intended dependency flow is:

```mermaid
flowchart TD
    OS["Windows signals"] --> PA["Platform adapters"]
    PA --> BE["Behaviour engine"]
    CF["Preferences and policy"] --> BE
    BE --> AC["Animation controller"]
    AC --> QML["Qt Quick character scene"]
    AI["Optional assistant"] --> BE
```

The platform layer observes permitted signals. The behaviour engine converts
signals into semantic states or animation commands. The animation controller
selects clips and blends transitions. QML renders the character and props. A
assistant may suggest high-level actions, but it must not directly
manipulate the renderer or Windows APIs.

### 5.1 Current source modules

`src/main.cpp` creates the Qt application and QML engine.

`src/app/CompanionController.*` is the QML-facing façade. It owns the timer,
behaviour engine, activity monitor, and persisted window location. Keep QML
exposure narrow and semantic.

`src/app/WindowPlacementController.*` keeps the companion in a visible screen
work area after startup, a monitor change, a DPI change, or a drag operation.
Its geometry policy is independent of Qt and covered by deterministic tests.

`src/core/StructuredLogger.*` writes bounded, local-only diagnostic records.
`src/core/SessionRecovery.*` identifies an unclean prior exit using a durable
active-session marker, then restores normal startup without sending data or
showing an intrusive dialog.

`src/animation/AnimationController.*` chooses semantic clips using request
priority, interruption rules, and fallbacks. The QML placeholder currently
renders those clips; blending and final assets remain the next 0.3 work.

`src/behavior/BehaviorEngine.*` is platform-independent business logic. It
currently implements waving, idle, sleeping, and wake transitions. This layer
must remain testable without Qt or Windows.

`src/platform/SystemActivityMonitor.*` defines the cross-platform interface and
factory. `src/platform/windows/WindowsActivityMonitor.*` implements the Windows
idle signal.

`src/platform/SystemStateMonitor.*` defines availability signals for the active
desktop session. `src/platform/windows/WindowsSystemStateMonitor.*` translates
Windows lock/unlock and display power events into that narrow interface.

`qml/Main.qml` owns the transparent window and dragging behaviour.

`qml/components/CharacterView.qml` is the stable renderer boundary. It accepts
the semantic animation clip and pause state, and delegates to
`CharacterRobot.qml` by default. Other renderers must plug in behind this
boundary rather than adding format-specific logic to `Main.qml`.

`src/character/` is the production character. `RobotRig` turns joint values
into bone transforms, `RobotAnimator` produces those values from semantic clips
and owns transitions, and `RobotItem` draws the result. The first two do not
depend on Qt and are covered by `RobotAnimatorTests`. New actions belong in
`RobotAnimator.cpp` as key poses; do not animate the character from QML.

The mesh comes from `assets/character/robot/build_mesh.py` and the shader packs
from `scripts/bake-shaders.ps1`. Both outputs are committed. Preview changes
with `RobotPreview` (configure with `-DDESKTOP_COMPANION_BUILD_TOOLS=ON`).

`qml/components/Character2DPrototype.qml` maps semantic clips to a transparent
six-pose sprite sheet. It is intentionally a format-evaluation asset rather
than the final character or production animation library.

`qml/components/RobotPlaceholder.qml` is disposable prototype art. It proves
state-driven animation and must not be mistaken for the final model.

`src/assistant/` is the optional assistant without any window or Windows call.
`Assistant` runs one conversation; `ClaudeProvider`, `OpenAiProvider` (OpenAI,
Gemini, NVIDIA NIM, DeepSeek, and custom HTTPS OpenAI-compatible services) and
`LocalProvider` are the ways to get an answer; `ToolBox` is the complete list of
what a model can ask for; `AssistantMemory` stores what the user allowed. `AssistantController`
connects it with the robot, `ChatWindow`, `VoiceInput` (whisper.cpp as a separate
program) and the Windows pieces in `platform/`: `SecretStore`, `GlobalShortcut`,
`Microphone` and `Speaker`.

### 5.2 Future modules

- `animation/`: clip registry, transition graph, interruption rules, blending.
- `behavior/`: event queue, priorities, cooldowns, weighted variations, routines.
- `platform/windows/`: battery, session, foreground-app, display, auto-start.
- `settings/`: typed configuration, migrations, settings UI.
- `persistence/`: local event/routine storage when `QSettings` becomes too small.
- `privacy/`: capability permissions, deny lists, audit history, data boundaries.
- `telemetry/`: local performance metrics; no remote telemetry by default.

## 6. Behaviour model

The finished companion should use hierarchical state plus short interruptible
actions. A single flat enum will eventually be insufficient, but it is correct
for Milestone 0.1.

Initial states:

| State | Entry | Behaviour | Exit |
| --- | --- | --- | --- |
| Waving | Application start or wake | Raises arm and waves | Greeting timer expires |
| Idle | Greeting ends | Gentle vertical breathing motion | User becomes inactive |
| Sleeping | Idle duration reaches threshold | Lies down, closes eyes, pulses chest light | New activity appears |

Planned high-level states include `Booting`, `Waking`, `Relaxing`, `Reading`,
`Observing`, `Drowsy`, `Sleeping`, `DoNotDisturb`, `Alerting`, and `Interacting`.

Every action should define:

- priority;
- minimum and maximum duration;
- whether it can be interrupted;
- valid source and destination states;
- cooldown;
- probability/weight;
- required prop;
- required system capability;
- animation clip and fallback clip.

System events should enter a bounded queue. Repeated low-value events should be
coalesced. A battery-critical event may interrupt reading; a routine look-around
must not interrupt a greeting. AI suggestions must have lower authority than
privacy, safety, and explicit user commands.

## 7. Performance requirements

These are starting budgets to validate on the target Windows laptop, not
promises already achieved:

| Condition | CPU target | Rendering target | Working memory target |
| --- | ---: | ---: | ---: |
| Sleeping/static | below 0.2% average | event-driven or 1-5 FPS | below 80 MB |
| Ordinary idle animation | below 1% average | 15-30 FPS | below 100 MB |
| Active gesture | below 3% average | 60 FPS briefly | below 130 MB |

Other requirements:

- No busy loops. Timers must be coarse where millisecond precision is unnecessary.
- Stop or reduce animation when the screen is locked or off.
- Avoid decoding large image sequences repeatedly.
- Keep textures compressed and bounded; unload uncommon prop assets.
- Never call a remote model because a timer tick occurred.
- Batch persisted changes and logs instead of writing every frame.
- Profile before introducing a custom renderer or abandoning Qt.

Measure release builds using Windows Task Manager, Windows Performance Recorder,
PresentMon or equivalent GPU tooling, and Qt's frame timing tools. Record the
laptop model, power plan, display scaling, monitor count, and test scenario.

## 8. Privacy and security model

### 8.1 Capability levels

**Level 0 — ambient only:** time, idle duration, battery state, lock/unlock,
display state. No content access. This is the default.

Level 0 as implemented also covers: the pointer position (to tell the robot
from the empty space around him, to follow a drag, and to glance at), the
position of the text cursor while he looks over, whether a mouse button
is down, whether a full-screen app or presentation is running, and where a
notification banner is on screen. Typing is inferred from these: the last-input
time advances while the pointer rests. No key is ever read.

**Level 1 — application awareness:** foreground application identity, such as
“VS Code is active,” without reading document content. Opt-in, with an
application deny list.

Implemented in `core/AppAwareness`: the foreground program's file name is
reduced to working, watching or focus and then dropped. It is off by default
and never logged. Browsers are deliberately in no category, because telling
private browsing apart would need window titles. Password managers, banking and
sign-in programs are always ignored, as is everything on the user's own list.

**Level 2 — explicit content sharing:** the user selects text/file/content and
asks the companion to inspect it. Nothing is captured silently. Implemented as
the assistant's chat: only what is typed, spoken or picked there is sent.

**Level 3 — approved automation:** the companion performs a scoped action after
clear permissions and, for risky actions, confirmation. Implemented in
`assistant/ToolBox`: off by default, a fixed list, every action confirmed.

The UI must show which level is active. Password managers, secure desktop,
private browsing, banking, authentication, and specified applications must be
excluded from observation by default.

### 8.2 Prohibited shortcuts

- Do not implement a global keyboard hook that records characters merely to
  detect typing.
- Do not continuously screenshot the desktop.
- Do not send foreground-window titles or file contents to a server by default.
- Do not store API keys in source code or plain settings.
- Do not let an AI response directly execute arbitrary shell commands.
- Do not hide data collection behind an animation feature.

Secrets are kept in the Windows Credential Manager. Automation goes through an
allowlisted tool layer with parameter validation; the log records which tool was
used and whether it was allowed, without its content. New tools must follow both.

## 9. Character and animation asset pipeline

### 9.1 Character design requirements

Preserve the supplied robot's identity while changing its proportions for a
desktop-sized character:

- dark navy/blue metallic body;
- bright cyan eyes and chest light;
- large head relative to body;
- headphones and antenna;
- expressive articulated hands;
- shorter torso and legs;
- readable silhouette at small sizes;
- simple enough geometry/materials for all-day rendering.

Before modelling, create front, side, and back orthographic concept views with
consistent proportions. Decide a canonical physical scale and joint naming
scheme. Props should be separate assets attached to named sockets.

### 9.2 Recommended rig

At minimum: root, pelvis, spine, chest, neck, head, antenna, shoulders, upper
arms, forearms, wrists, fingers or simplified hand controls, thighs, lower
legs, feet, and optional headphone/ear controls. Eye glow and chest glow should
be independently animatable material parameters.

### 9.3 Initial animation list

1. Neutral idle loop.
2. Wave greeting.
3. Drowsy transition.
4. Lie down or enter bed.
5. Sleeping loop.
6. Wake, check watch, and stretch.
7. Walk or short shuffle.
8. Pull chair and sit.
9. Read book loop and page turn.
10. Turn chair toward screen.
11. Observe, nod, shake head, and thumbs-up.
12. Return to neutral.

Every clip should include a neutral-compatible entry/exit or a transition clip.
Root motion policy must be explicit so the character does not drift from its
desktop position.

### 9.4 Runtime format decision gate

**Decided 30 December 2026:** real-time 3D through a small purpose-built
renderer on Qt's `QQuickRhiItem`. Sprites cannot blend between poses, and Qt
Quick 3D exceeded the CPU and memory budgets. The original gate is kept below
for context.

Do not decide between real-time 3D and rendered 2D solely by visual preference.
Build one representative idle, wave, and chair-turn sequence in both candidate
formats. Compare package size, memory, average CPU/GPU, visual quality at 125%
and 150% display scaling, animation-authoring time, and transition flexibility.

## 10. Milestone roadmap

### Milestone 0.1 — Native foundation (current)

Goal: prove the character can occupy the desktop reliably.

Done in source: transparent/topmost window, placeholder robot, dragging, saved
position, idle detection, wave/idle/sleep loop, and behaviour test.

Exit criteria:

- Builds and launches on the target Windows laptop.
- Correct transparency and always-on-top behaviour.
- Correct placement on 100%, 125%, and 150% scaling.
- Works on at least one secondary monitor test.
- State loop works after several sleep/wake cycles.
- Release-build resource measurements are recorded.
- No crash after an eight-hour idle test.

### Milestone 0.2 — Desktop-quality shell

- Intentional click-through mode, reversible from the system tray. Alpha-aware
  hit testing remains a later refinement once final character geometry exists.
- Right-click/tray menu: pause, sleep, wake, and quit. A settings window is
  deferred until typed preferences exist.
- Screen-edge clamping and monitor-change recovery.
- Session lock/unlock and display sleep/wake events.
- Windows auto-start as an explicit user setting.
- Structured logging with rotation and privacy-safe fields.
- Crash handling and recovery of settings.

### Milestone 0.3 — Final character proof

- Shortened final robot design.
- Chosen 2D/3D runtime format.
- Idle, wave, drowsy, sleep, and wake production animations.
- Animation controller with clips, priorities, blending, and fallbacks.
- Performance comparison documented.

The animation-controller foundation is implemented with placeholder visuals:
idle, wave, drowsy, sleep, and wake clips are now semantic controller outputs.
The character-view boundary is also implemented, with the procedural robot as
its fallback renderer. The remaining milestone work is reducing the current
idle render cost, selecting a final 2D/3D runtime format, creating the
production character, and profiling representative animations.

### Milestone 0.4 — Props and routines (built)

- Bed, chair, watch, and book.
- Morning/startup routine.
- Reading/relaxing variations.
- Probabilities and cooldowns.
- User-configurable quiet mode and sleep threshold.
- Added: sizes from about 110 to 250 pixels tall, 140 by default.
- Added: he lives on the lower screen edge. Lifted and let go, he hops,
  somersaults into a superhero landing, or parachutes, depending on the height
  (`core/DropPhysics`, `app/DropController`).

Actions are data in `behavior/ActionCatalog.h`: priority, duration range,
cooldown and weight. Props are parts of the robot mesh on their own bones,
scaled in and out by pose channels, and are not drawn while absent.

### Milestone 0.5 — System awareness (built)

- Battery and charging reactions.
- Foreground application category, opt-in.
- Typing-activity signal without typed-content collection.
- Notification reaction policy.
- Per-application privacy deny list.

Notification policy: one glance per banner, at most every 45 seconds, merged
while waiting, dropped after 12 seconds, never in quiet mode or during
full-screen apps. If the banner would cover him he first hops aside, and
returns when it is gone. Only a low battery gets through quiet mode.

Company while typing: a look every 20 to 45 seconds, with a thumbs up after one
or two of them.

### Milestone 1.0 — Stable desktop pet

- Installer/uninstaller, signed binaries, update strategy.
- Settings and onboarding.
- Tested resource budgets and long-run stability.
- Complete privacy explanation.
- Character and core routine library polished.

Built: per-user installer and portable zip (`packaging/`, `scripts/package.ps1`),
start with Windows (`platform/AutoStart`), one companion at a time
(`platform/SingleInstance`), welcome window, `PRIVACY.md` shown inside the app,
and GitHub workflows for tests and releases (`RELEASING.md`).

Decided 31 December 2026:

- The licence is GPL-3.0. Qt stays dynamically linked under the LGPL-3.0.
- Updates: a menu item opens the releases page. The app does not look for updates itself.
- The first releases are unsigned; free signing for open source comes later.
- Releases stay at 0.9.x until the open checks in section 13 are done.
- The repository is public. It holds no personal names, addresses or folder
  paths; the owner appears only as JCDWHIZ.

### Post-1.0 — Optional assistant (built)

- User-invoked text/voice interface.
- Local memory schema with review/delete controls.
- Provider-neutral AI interface.
- Explicit content sharing.
- Permissioned tools and confirmations.
- Offline/local model evaluation where suitable.

Built, and off by default. Speech becomes text with whisper.cpp, model
`base-q5_1`: 1.3 seconds for a 5.5-second sentence on the development laptop.
The model is a separate download so that the installer stays small. Answers can be
read aloud by the Windows voice. Local language models were not evaluated: the
development laptop has none installed.

## 11. Development workflow

### 11.1 Branch and commit discipline

Initialise Git in the project folder before substantial Windows-side edits.
Use small commits that leave the build working. Suggested prefixes:
`feat:`, `fix:`, `perf:`, `test:`, `docs:`, `build:`, and `refactor:`.

Do not commit `build/`, Qt deployment output, IDE caches, personal API keys,
logs, or large source art without deciding how binary assets will be managed.

### 11.2 Definition of done for a change

A change is complete only when:

1. The code builds in Debug and Release where relevant.
2. Relevant tests pass.
3. The actual desktop behaviour is manually checked.
4. CPU/memory impact is measured for performance-sensitive work.
5. `CHANGELOG.md` is updated.
6. This blueprint is updated if a durable decision changed.
7. Known limitations are written down rather than hidden.

### 11.3 Coding rules

- C++20, RAII, smart pointers, value semantics where sensible.
- No owning raw pointers.
- Platform-specific code stays behind interfaces.
- Behaviour logic must not depend on QML.
- QML must not call Windows APIs.
- Avoid premature threads; document ownership before adding any.
- Use `std::chrono` for durations and time points.
- Treat compiler warnings as issues; the project enables high warning levels.
- Prefer deterministic tests with injected time over sleeping in tests.

## 12. Windows setup and first validation

Install Visual Studio 2022 or its Build Tools with Desktop development with C++,
a recent Windows SDK, CMake, Ninja, and a Qt 6 MSVC 64-bit kit. Open Developer
PowerShell for VS 2022 in the project root.

If Qt is not found, set `CMAKE_PREFIX_PATH` to the installed Qt MSVC kit. Then:

```powershell
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug
.\build\debug\DesktopCompanion.exe
```

For Release:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release
```

Qt DLL deployment is a later packaging step. During early development, running
from a Qt-configured terminal or Qt Creator is acceptable.

### First-run checklist

- Window background is truly transparent.
- Robot starts near the bottom-right usable screen area.
- It waves, then idles.
- After 10 minutes of no input (configurable) it goes to bed.
- New mouse/keyboard activity wakes it.
- Dragging lifts him; letting go brings him back to the lower edge.
- Position survives restart.
- It remains visible above ordinary windows.
- It does not appear as a normal taskbar application.
- Empty transparent regions do not create unacceptable click blocking.
- It remains on-screen after changing display scaling or disconnecting a monitor.

Capture failures with Windows version, Qt version, compiler version, monitor
layout, display scaling, reproduction steps, and logs.

## 13. Current known issues and deliberate deferrals

The project now builds in Debug and Release on the target Windows environment,
and the platform-independent behaviour test passes in both configurations.
The remaining first-run work is manual validation of transparency, tray
behaviour, DPI scaling, and multi-monitor recovery.

Open checks before version 1.0:

- The notification reaction has not been seen with a real banner. The
  development laptop files notifications without showing banners, and banners
  are what is detected.
- Charger and low-battery reactions are tested with simulated readings only.
- Lock/unlock, a second monitor, 125%/150% scaling and an all-day run.
- The GitHub workflows have not run yet.
- The assistant has been tested with stand-in servers only, not with a real
  Claude key or local model, and speech with a generated voice only.
- Typing is an inference: long wheel scrolling with a resting pointer looks
  the same.

The window is rectangular, but clicks beside the robot and his furniture fall
through to what is behind (`app/InputRegionController`). The tray still offers
whole-window click-through.

Manual wave, sleep, and wake actions now use tested behaviour-engine commands.
Manual sleep remains active until manually woken; automatic sleep still wakes
when new activity is detected.

Screen clamping, monitor-change recovery, session lock/unlock, and display
sleep/wake suspension are implemented in source. They still need a manual
multi-monitor and lock-screen validation pass on the target laptop.

Local rotating logs and interrupted-session recovery are implemented. The logs
record only lifecycle and companion-state metadata; they exclude content,
window titles, paths, credentials, and typed input.

The first Release baseline is recorded in `docs/PERFORMANCE_BASELINE.md`.
Two continuous-animation idle samples exceeded the below-1% CPU target. The
procedural renderer now bounds idle updates to 15 FPS and sleeping updates to
5 FPS; a post-change idle sample averaged 0.332% CPU and 54.48 MB working set.
Both 2D and 3D proofs must preserve this bounded-update behavior and be
measured against that result.

The 2D proof has also met the current idle budgets at 0.968% CPU and 65.68 MB
working set. Pinned wave and sleeping samples also met their active and sleep
budgets at 0.000% and 0.019% CPU respectively. Human visual verification of
the six 2D poses is complete. The revised rigged GLB character is now converted
ahead of time into Qt Quick 3D meshes, textures, and QML and maps the existing
semantic clips to its rig, eyes, and five mouth morph targets. Its final idle
sample averaged 2.453% CPU and 133.73 MB working set, so it remains an optional
visual proof rather than the production default. Human visual review remains
required before the final renderer decision.

## 14. Exact continuation procedure

When returning to the project:

1. Read `README.md`.
2. Read the latest section of `docs/CHANGELOG.md`.
3. Read this document's current status, known issues, and next action.
4. Run `git status` and preserve unrelated work.
5. Configure/build the Debug preset.
6. Run tests.
7. Launch the application and reproduce the current milestone once.
8. Select one roadmap task with explicit acceptance criteria.
9. Implement it without crossing privacy capability levels accidentally.
10. Test Debug and Release as appropriate.
11. Update the change log and durable documentation.
12. Commit the coherent change.

If an AI coding assistant is used, give it this blueprint, the README, the
change log, the relevant source files, the current `git status`, and the single
next acceptance criterion. Do not ask it to “finish the whole companion” in one
step.

## 15. Immediate next action

1. Publish 0.9.0 as described in `RELEASING.md`.
2. Work through the open checks in section 13.
3. Apply for free open-source code signing, then release 1.0.

Do not add screen reading or further automation before that.
