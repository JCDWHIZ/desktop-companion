# Contributing to Desktop Companion

Thanks for helping make Desktop Companion better! Whether you're reporting a
bug, proposing an animation, improving AI provider support, refining the UI, or
tightening up documentation, contributions are welcome.

By contributing to this repository, you agree that your contributions will be
licensed under the [GPL-3.0](LICENSE) license (the same license as the
project).

## Before you start

Desktop Companion follows a few core principles that pull requests should
respect (see [docs/PROJECT_BLUEPRINT.md](docs/PROJECT_BLUEPRINT.md) and
[docs/PRIVACY.md](docs/PRIVACY.md) for the full details):

- **Character first, assistant second:** The companion must stay complete and
  useful with the optional AI assistant turned off and without an internet
  connection.
- **Strict privacy by default:** Never capture keystrokes, screenshots, window
  titles, or notification contents. Do not make background network requests
  without explicit user action. Store API keys only in the Windows Credential
  Manager via `SecretStore` — never in settings, logs, or files.
- **Performance is a feature:** The companion runs all day. Keep idle CPU/GPU
  wakeups low and avoid unnecessary timers or redraws.
- **Respect module boundaries:**
  - Keep `src/behavior/` platform-neutral (no Qt and no Windows API calls).
  - Keep platform-specific Win32 code inside `src/platform/windows/`.
  - Keep Qt **dynamically linked** to preserve LGPL-3.0 compliance (see
    [packaging/THIRD-PARTY.txt](packaging/THIRD-PARTY.txt)).
- **No personal paths or secrets:** Never commit API keys, `.env` files, or
  hardcoded user folder paths. CI checks for personal folder paths on every pull
  request.

## Ways to contribute

- **Report a bug** using the bug report issue template.
- **Suggest a feature or animation** using the feature request issue template.
- **Improve code, UI, or tests:**
  - Behavior logic and routines: `src/behavior/` and `src/core/`
  - 3D character rig, motion, and shaders: `src/character/` and
    `assets/character/robot/`
  - Windows integration: `src/platform/windows/`
  - Optional assistant and providers: `src/assistant/`
  - Dialogs, chat window, and theme: `src/app/` (see `src/app/Theme.cpp`)
- **Improve documentation** (`README.md`, `docs/`) or test coverage (`tests/`).

For larger changes or new features, please open an issue first so we can agree
on the direction and make sure it fits the project's privacy and performance
goals.

## Local development setup

1. **Fork and clone** the repository:

   ```powershell
   git clone https://github.com/<your-username>/Desktop-companion.git
   cd Desktop-companion
   ```

2. **Install dependencies** (Windows 10/11 64-bit, Visual Studio 2022 Build
   Tools with C++, CMake 3.24+, Ninja, and Qt 6.7+ MSVC 64-bit kit — or MSYS2
   UCRT64):

   ```powershell
   .\scripts\install-dependencies.ps1
   ```

3. **Build, test, and run** with the helper script:

   ```powershell
   .\start.ps1
   ```

   Or build and test manually with CMake presets:

   ```powershell
   cmake --preset windows-debug
   cmake --build --preset windows-debug
   ctest --preset windows-debug --output-on-failure
   ```

   With MSYS2 UCRT64:

   ```powershell
   $env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
   cmake --preset msys2-ucrt64-3d
   cmake --build --preset msys2-ucrt64-3d
   ctest --preset msys2-ucrt64-3d --output-on-failure
   ```

### Working on the 3D character

- Preview animation changes as a contact sheet without launching the full app:

  ```powershell
  cmake --preset windows-release -DDESKTOP_COMPANION_BUILD_TOOLS=ON
  cmake --build --preset windows-release --target RobotPreview
  .\build\release\RobotPreview.exe sheet.png 8 1 "#6e7382" wave:3.4:0.2 idle:2:0.2
  ```

- Rerun `assets/character/robot/build_mesh.py` after changing mesh geometry.
- Rerun `scripts/bake-shaders.ps1` after changing any shader in
  `src/character/shaders/`.

### Building speech recognition locally (optional)

Run `.\scripts\build-whisper.ps1` once in a Developer PowerShell if you are
working on voice input.

## Pull request workflow

1. Create a feature branch from `main` (e.g., `git switch -c feat/my-change`).
2. Keep changes focused and well-scoped.
3. Follow the project's C++20 style and keep builds warning-free under MSVC
   `/W4` and GCC `-Wall -Wextra -Wpedantic`.
4. Add or update unit tests in `tests/` when changing behavior, parsing,
   providers, or core logic, and make sure the full CTest suite passes.
5. Update `docs/CHANGELOG.md` for meaningful user-facing or engineering changes,
   and update `docs/PROJECT_BLUEPRINT.md` if you change architecture, privacy
   rules, or roadmap decisions.
6. Push your branch and open a pull request against `main`, filling out the PR
   template. The `Build and test` GitHub Actions workflow will run
   automatically on Windows to check paths, build the project, and execute the
   tests.

## Reporting bugs

When opening a bug report, please include:

- Desktop Companion version and whether you used the installer, portable zip, or
  a source build.
- Windows version and build (e.g., Windows 11 24H2).
- Clear steps to reproduce, expected behavior, and actual behavior.
- Relevant lines from the local diagnostic log in
  `%LOCALAPPDATA%\JCDWHIZ\DesktopCompanion` (review before pasting — logs never
  include chat content or API keys, only events and warnings).

## Security and privacy issues

If you discover a security vulnerability or privacy leak (for example, data
leaving the computer unexpectedly or an issue with `SecretStore` / tool
permissions), please **do not** open a public issue. Use GitHub's **Security >
Report a vulnerability** feature on this repository so it can be investigated
and fixed privately first.

## Releases

Release tags and packaging are maintained by project maintainers. See
[docs/RELEASING.md](docs/RELEASING.md) for how releases are built and published.
