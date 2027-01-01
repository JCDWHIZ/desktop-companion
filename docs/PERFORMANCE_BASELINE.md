# Performance Baseline

This document records repeatable release-build resource measurements before
the final character renderer is selected. Measurements are local-only and do
not enable telemetry.

## 2026-11-16 — Procedural placeholder baseline

### Environment

- Build: Windows Release, commit `6f447a2`
- Qt: 6.8.2, MSVC 2022 64-bit kit
- Logical processors: 4
- Renderer: `RobotPlaceholder.qml`
- Observed behavior state: `idle`, confirmed from the local structured log

### Measurements

CPU percentage is normalized across all logical processors. Working-set and
private-memory values were sampled once per second from the running Release
process.

| Scenario | Sample | Average CPU | Average working set | Peak working set | Average private memory |
| --- | ---: | ---: | ---: | ---: | ---: |
| Idle placeholder | 15 seconds | 9.635% | 62.84 MB | 62.84 MB | 34.53 MB |
| Idle placeholder, repeat | 20 seconds | 6.738% | 62.79 MB | 62.79 MB | 34.45 MB |
| Idle placeholder, bounded 15 FPS | 20 seconds | 0.332% | 54.48 MB | 54.48 MB | 34.05 MB |

### Result

- Memory is within the current idle target of less than 100 MB.
- The original continuous QML animation exceeded the idle CPU target.
- Bounding placeholder idle updates to approximately 15 FPS reduced average
  CPU to 0.332%, within the current below-1% target.
- The process remained responsive during every sample.
- The 2D/3D proofs must retain the bounded-update behavior and be measured
  against this post-change result.

### Repeating a measurement

Launch the Release application, find its process ID, then run:

```powershell
.\scripts\measure-performance.ps1 -ProcessId <pid> -DurationSeconds 20
```

The script prints JSON and can persist a sample when `-OutputPath` is supplied.
Use the same duration and idle scenario for every renderer comparison.

For a controlled 2D wave sample, launch the application with:

```powershell
.\start.ps1 -Release -ApplicationArguments '--renderer', '2d', '--benchmark-clip', 'wave'
```

Then provide the process ID to the sampler with `-Scenario wave -Renderer twoDimensional`.
Replace `wave` with any supported semantic clip. Benchmark launches pin the
chosen clip and hide the tray so normal behavior transitions cannot affect the
sample.

## 2026-11-16 — 2D sprite proof baseline

### Environment

- Build: Windows Release with `Character2DPrototype.qml` selected by default
- Qt: 6.8.2, MSVC 2022 64-bit kit
- Logical processors: 4
- Observed behavior state: `idle`, confirmed from the local structured log

### Measurement

| Scenario | Sample | Average CPU | Average working set | Peak working set | Average private memory |
| --- | ---: | ---: | ---: | ---: | ---: |
| Idle 2D sprite proof | 20.572 seconds | 0.968% | 65.68 MB | 66.94 MB | 38.45 MB |
| Wave 2D sprite proof | 20.600 seconds | 0.000% | 57.70 MB | 57.72 MB | 36.82 MB |
| Sleep 2D sprite proof | 20.531 seconds | 0.019% | 57.75 MB | 57.76 MB | 37.06 MB |

### Result

- The 2D proof remains inside the below-1% idle CPU target, with limited
  headroom compared with the procedural placeholder baseline.
- Memory remains inside the below-100 MB idle target.
- The pinned wave sample is within the below-3% active-gesture target.
- The pinned sleep sample is within the below-0.2% sleeping target.
- The image is bundled at
  `:/qt/qml/DesktopCompanion/assets/character/2d/robot-six-poses.png`.
- Human visual verification of the six sprite poses remains required before
  choosing a final runtime format.

### Manual checks still required

The transparent `Qt.Tool` window is not exposed through the available Windows
UI Automation surface. A person must visually confirm:

- true background transparency and always-on-top behavior;
- tray actions and recovery from whole-window click-through;
- dragging and saved placement;
- 100%, 125%, and 150% display scaling;
- monitor disconnect/reconnect recovery;
- lock/unlock and display sleep/wake behavior.

Do not mark these checks as passed based only on the successful launch or the
automated test suite.

## 2026-11-17 — Local Quick 3D proof ready for comparison

- The local MSYS2/UCRT64 Qt Quick 3D build compiled successfully and all four
  unit-test targets passed.
- A five-second `--renderer 3d --benchmark-clip wave` smoke test remained
  running with no QML/runtime errors.
- The supplied rigged GLB subsequently replaced the primitive proof. A
  seven-second pinned wave launch loaded the embedded asset without QML
  warnings; this confirms integration but is not a performance measurement.
- This proof uses a separate Qt 6.12 UCRT64/GCC build, so its measurements must
  be recorded as a toolchain comparison, not directly substituted for the MSVC
  Qt 6.8.2 release baseline.
- The next measurement is a 20-second 3D idle, wave, and sleep sample using
  the existing sampler; only after that comparison should the runtime format be
  selected.

## 2026-11-19 — Revised 3D asset and offline-import baseline

The revised GLB initially loaded through `RuntimeLoader` at 12.148% average
idle CPU, 234.03 MB average working set, and 236.36 MB average private memory.
Its ten embedded tracks were all active at once, competing with the semantic
pose controller. Removing those tracks reduced CPU to 4.989%, but runtime
Assimp loading still averaged 229.06 MB working set.

The final proof uses Qt Balsam output generated ahead of time, removes the ten
automatic timelines, and retains the original GLB only as the editable source.
Runtime textures are capped at 512 pixels because the character is displayed
in a 210-by-275 logical-pixel window.

| Scenario | Sample | Average CPU | Average working set | Peak working set | Average private memory |
| --- | ---: | ---: | ---: | ---: | ---: |
| Idle 3D | 20.379 seconds | 2.453% | 133.73 MB | 133.78 MB | 127.33 MB |
| Wave 3D | 20.395 seconds | 3.103% | 135.19 MB | 135.28 MB | 128.18 MB |
| Sleep 3D | 20.254 seconds | 1.176% | 134.85 MB | 135.06 MB | 128.82 MB |

The offline pipeline removes about 100 MB from the original runtime-loaded
idle result, but the 3D proof still exceeds the below-1% idle CPU and below-100
MB working-set targets. It remains an optional visual proof; the measured 2D
renderer remains the production default pending a deliberate format decision.

## 2026-12-30 — Production character (`RobotItem`)

Optimised build, Qt 6.8.2 MSVC, 4 logical processors (i5-6300U, HD Graphics
520). Measured with `RobotPreview --live <clip>`, which hosts only the
character, because antivirus had quarantined the Release application. Other
programs were running, so treat CPU values as approximate.

| Scenario | Frame rate | Average CPU | Target | Working set |
| --- | ---: | ---: | ---: | ---: |
| Idle | 30, 60 while turning | 1.33% | 1% | 43 MB |
| Wave | 60 | 2.37% | 3% | 42 MB |
| Sleep | 12 | 0.4-0.6% | 0.2% | 42 MB |

The complete application used 85 MB in Debug. Idle and sleep remain above
target; the frame rates in `RobotAnimator::suggestedFrameRate` are the control
to adjust. Repeat with the Release application once it can run.

## 2026-12-30 — Smaller character with props

Same machine and method, at the new default size of 173x237 pixels.

| Scenario | Average CPU | Target | Working set |
| --- | ---: | ---: | ---: |
| Idle | 1.38% | 1% | 42 MB |
| Read | 0.94% | 1% | 41 MB |
| Type | 0.83% | 1% | 41 MB |
| Sleep | 0.31% | 0.2% | 41 MB |

Idle was measured alone, the others together. The complete Debug application
used 1.76% while idling (3.82% before) and 77 MB. A later sample gave 1.89% and
76 MB; a pinned clip skips the banner check, so neither figure includes it.

## 2026-12-30 — Frames only when something moved

Share of all four logical processors by process times. Cycle counts, which also
catch very short bursts, are in brackets. Conditions differ between rows; only
values in the same row, taken at the same time, can be compared.

| Idle, side by side | First | Second |
| --- | ---: | ---: |
| Optimised (MSYS2): before / after | 2.01% (2.83%) | 1.42% (1.98%) |
| Optimised (MSYS2): before / after | 2.99% (3.33%) | 1.84% (2.45%) |
| Debug / optimised, both after | 1.24% (2.32%) | 0.91% (1.26%) |
| Debug / optimised, both after | 1.53% (2.50%) | 1.07% (1.55%) |

The optimised application running normally, banner check included, used 1.01%
on a quiet machine (measured just before the calm rate went from 30 to 24) and
2.25% on a busy one. Sleep is unchanged. Without any
drawing the application uses about 0.15% (cycles), so frames are the cost.

## 2026-12-31 — Packaged Release, version 0.9.0

The program from the installer (MSVC Release, Qt 6.8.2), idle clip pinned, one
visible robot, three 13-second samples: 0.36%, 0.57% and 0.42% CPU, 52 MB working
set. This meets the idle targets. Sleep and an all-day run were not measured.
