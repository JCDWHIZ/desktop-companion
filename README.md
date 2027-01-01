# Desktop Companion

A lightweight, native Windows desktop companion written in C++20: a small robot
who lives on the bottom edge of the screen, keeps himself busy, and notices
what is going on without looking at anything private.

## Demo

![Desktop Companion demo](docs/media/demo.gif)

[Watch the full HD demo video (MP4)](docs/media/demo.mp4)

## Install

Download the setup file from the
[releases page](https://github.com/JCDWHIZ/Desktop-companion/releases) and open
it. It needs 64-bit Windows 10 (version 1809) or newer and no administrator
password. Prefer not to install? Unpack the portable zip and start
`DesktopCompanion.exe`.

The files are not signed yet, so Windows may show "Windows protected your PC".
If you downloaded from the page above and want to continue, choose **More info**
and **Run anyway**. `SHA256SUMS.txt` lets you check the download.

Right-click his face next to the clock for all his options. To remove him, use
**Settings > Apps** in Windows.

## Current status: Milestone 1.0 in progress

The optional assistant is built too and off by default; he must stay complete
without it.

Implemented:

- Real-time 3D toon-shaded robot with continuous, interruptible motion
- Lives on the lower screen edge; lifted and dropped, he hops, somersaults or
  parachutes back down
- Four sizes, from about 110 to 250 pixels tall
- Reads, relaxes, checks his watch, and goes to bed when you are away
- Morning routine on the first start of the day
- Types along on his own laptop, looks over at your writing, gives a thumbs up
- Looks at notifications and hops out of their way
- Reacts to the charger and a low battery
- Optional app awareness with a deny list, off by default
- Quiet mode, bedtime and reactions in a settings window
- Clicks beside him reach the windows behind
- Suspends while the session is locked or the display sleeps
- Local rotating diagnostic logs and interrupted-session recovery
- Platform-neutral behaviour engine with tests
- Installer, uninstaller and portable version
- Optional start with Windows, off by default
- Welcome window, and privacy details inside the app
- Optional assistant: chat by text or voice, with OpenAI (ChatGPT), Google Gemini,
  NVIDIA NIM (Nemotron & more), DeepSeek, Claude, any OpenAI-compatible HTTPS
  service, or a local model on your own computer; a memory you control; actions he
  asks permission for

Not yet implemented:

- Signed release

## Talking to him & connecting an API key

The optional assistant is **off by default**. To turn it on:

1. Right-click his face next to the clock and choose **Talk to him** (or open
   **Settings > Assistant...**).
2. In **Answers come from**, pick your AI provider.
3. Paste your API key into **API key** (it is saved encrypted in the Windows
   Credential Manager — never in project files, logs, or plain-text settings).
   Press Tab or click outside the field (or click **Talk to him** / **Close**) to
   save it.
4. Pick a preset in **Model**, type any model ID supported by that provider, or
   click **Refresh** to fetch the live list of available models from your
   provider (or local Ollama / LM Studio server).
5. Click **Talk to him** (or double-click him / press `Ctrl+Alt+Space`).

### Supported providers & where to get API keys

| Provider | Where to get an API key | Example model IDs | Notes |
| --- | --- | --- | --- |
| **OpenAI (ChatGPT)** | [platform.openai.com/api-keys](https://platform.openai.com/api-keys) | `gpt-6-luna`, `gpt-6.2-sol`, `gpt-6.3-astra`, `gpt-6.2-astra` | Billed by API use; separate from a ChatGPT subscription. |
| **Google Gemini** | [aistudio.google.com/apikey](https://aistudio.google.com/apikey) | `gemini-3.6-flash`, `gemini-3.5-flash-lite`, `gemini-4-hydrogen`, `gemini-4-neon`, `gemini-4-carbon` | Offers a free tier with rate limits; paid tiers bill by use. |
| **NVIDIA NIM (Nemotron & more)** | [build.nvidia.com](https://build.nvidia.com/) (open any model, click **Get API Key**) | `nvidia/nemotron-3.5-bolt-e4b`, `nvidia/nemotron-3.5-lightning-30b-a3b`, `nvidia/nemotron-3.5-super-vl-120b-a12b`, `nvidia/nemotron-3-ultra-550b-a55b`, `nvidia/nemotron-3-nano-omni-30b-a3b-reasoning` | Gives access to Nemotron 3.5, Nemotron 3 Ultra, and other hosted models. |
| **DeepSeek** | [platform.deepseek.com/api_keys](https://platform.deepseek.com/api_keys) | `deepseek-flash`, `deepseek-v4-pro` | Billed from your DeepSeek API balance. |
| **Claude (Anthropic)** | [platform.claude.com](https://platform.claude.com/) | `claude-opus-5-6`, `claude-sonnet-5-6`, `claude-fable-5-2`, `claude-haiku-5-5` | Billed by API use; separate from a claude.ai subscription. |
| **Other OpenAI-compatible (HTTPS)** | Your provider's dashboard (e.g. OpenRouter, Groq, xAI, Mistral, Together AI) | e.g. `openai/gpt-6-luna` or any ID from **Refresh** | Enter the HTTPS **Base URL** (e.g. `https://openrouter.ai/api/v1`, `https://api.groq.com/openai/v1`, `https://api.x.ai/v1`). HTTPS is required. |
| **Local model (no key needed)** | [Ollama](https://ollama.com/) or LM Studio on this computer | Whatever `ollama list` shows (or click **Refresh**) | Free and offline; address must be `localhost` / loopback (default `http://localhost:11434`). |

Each provider keeps its own key in Windows Credential Manager, so you can switch
between providers without re-entering keys. To delete a key, click **Remove** next
to the key field.

> **Always up to date:** The **Model** dropdown is editable and has a **Refresh**
> button that queries your active provider's `/models` endpoint on demand, so you
> can always pull newly released models without waiting for an app update.

To speak instead of typing, download speech recognition once in the same settings
(60 MB); it runs locally on your computer.

## Privacy

He never sees which keys you press, what a notification says, window titles or
screen contents. Nothing leaves the computer unless you turn on the assistant and
send a message. The full explanation is in
[PRIVACY.md](docs/PRIVACY.md). By default he only knows the
time, when the last input happened, where the pointer and text cursor are, the
battery and screen state, where a notification is showing, and whether an app is
full-screen. If you
allow it in the settings, he also uses the file name of the program in front to
tell work, video and calls apart.

## Technology

| Layer | Choice |
| --- | --- |
| Core and platform integration | C++20 |
| Character window and 2D animation | Qt 6 Quick/QML |
| Build system | CMake + Ninja |
| Windows activity detection | Win32 `GetLastInputInfo` |
| Automated checks | CTest + C++ assertions initially |
| Future local settings | `QSettings`, later SQLite if needed |

Read [PROJECT_BLUEPRINT.md](docs/PROJECT_BLUEPRINT.md) before making major
changes. It contains the architecture, performance targets, roadmap, privacy
rules, asset pipeline, and exact continuation procedure. Record all meaningful
work in [CHANGELOG.md](docs/CHANGELOG.md).

## Windows prerequisites

1. Windows 10 or 11, 64-bit.
2. Visual Studio 2022 Build Tools or Visual Studio 2022 with **Desktop
   development with C++** and a recent Windows SDK.
3. CMake 3.24 or newer.
4. Ninja.
5. Qt 6.7 or newer with the MSVC 64-bit kit and Qt Quick/QML components.

The easiest Qt installation route is the official Qt installer. Select one
MSVC 64-bit Qt kit matching the installed Visual Studio toolchain. Keep Qt
dynamically linked; its licence relies on that.

## Quick Start (Automated)

The repository provides automated scripts that detect your compiler, configure Qt, build the project, run tests, and launch the application:

### 1. Install & Verify Dependencies

Run the dependency helper:

```powershell
.\scripts\install-dependencies.ps1
# or simply double-click install-dependencies.bat
```

This verifies Visual Studio, CMake, and Ninja, and can automatically download and install official Qt 6 binaries (via `aqtinstall`) if you don't already have Qt 6 installed.

### 2. Build & Start the Application

Once dependencies are installed, start the project from any terminal:

```powershell
.\start.ps1
# or simply double-click start.bat
```

This automatically:
- Chooses the optimised MSYS2 build if its tools are in `C:\msys64\ucrt64`, and
  the MSVC Debug build otherwise. Debug needs clearly more processor time.
- Initializes the MSVC developer environment if needed and detects the Qt 6 kit.
- Configures CMake with the matching preset.
- Builds the application and runs behavior unit tests.
- Configures the runtime DLL path and launches `DesktopCompanion.exe`.

To choose a build yourself:
```powershell
.\start.ps1 -Preset windows-debug   # for development
.\start.ps1 -Release                # optimised MSVC build
```

---

## Manual Build on Windows

If you prefer building manually, open **Developer PowerShell for VS 2022**, then run:

```powershell
cd "C:\path\to\desktop-companion"

# If CMake cannot locate Qt, point this at the installed Qt MSVC kit.
$env:CMAKE_PREFIX_PATH = "C:\Qt\6.x.x\msvc2022_64"

cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug
.\build\debug\DesktopCompanion.exe
```

Replace `6.x.x` with the installed Qt version. Qt Creator can also open the
root `CMakeLists.txt`, select the MSVC 64-bit kit, configure, and run.

Alternatively, the configuration script performs configuration, compilation, tests,
and optional launch:

```powershell
.\scripts\configure-windows.ps1 `
    -QtRoot "C:\Qt\6.x.x\msvc2022_64" `
    -Preset windows-debug `
    -Run
```

## Working on the character

The robot's motion is in `src/character/RobotAnimator.cpp`. To see a change as
a contact sheet without launching the app:

```powershell
cmake --preset windows-release -DDESKTOP_COMPANION_BUILD_TOOLS=ON
cmake --build --preset windows-release --target RobotPreview
.\build\release\RobotPreview.exe sheet.png 8 1 "#6e7382" wave:3.4:0.2 idle:2:0.2
```

Rerun `assets/character/robot/build_mesh.py` after changing his shape and
`scripts/bake-shaders.ps1` after changing a shader.

## Building with MSYS2 instead of MSVC

`.\start.ps1 -Preset msys2-ucrt64-3d` builds the same application with GCC and
the MSYS2/UCRT64 Qt packages; `start.bat` uses it by default when available. Add `-ApplicationArguments '--benchmark-clip',
'wave'` (or `idle` / `sleep`) with any preset to pin a clip for measurements.

## Testing the behaviour

- On launch he waves for about 3.4 seconds, then idles. The first launch of a
  day starts in bed instead; the tray's **Do something > Morning routine**
  repeats it.
- Drag him up and let go at different heights.
- Type for a few seconds; he gets out his own laptop. Keep going and he looks
  over, then gives a thumbs up.
- Put him in the lower right corner and wait for a notification.
- **Do something** in the tray menu starts any routine right away.
- He goes to bed after 10 minutes without input. Choose 5 in the settings to
  see it sooner. Any input wakes him.
- `.\build\debug\DesktopCompanion.exe --settings` opens the settings directly.

Only one companion runs at a time. Starting him again opens his settings, and
`DesktopCompanion.exe --quit` ends him.

## Repository map

```text
assets/character/robot/   mesh generator and generated mesh
docs/                     blueprint, change log, privacy, releasing
packaging/                installer script, icon, licence texts
qml/                      window and renderer selection
scripts/                  setup, shader baking, measuring
src/animation/            clip names and controller
src/app/                  controller, tray, settings, chat, dragging and falling
src/assistant/            conversation, models, memory, permitted tools; no windows
src/behavior/             decides what he does; no Qt, no Windows
src/character/            rig, motion and renderer
src/core/                 preferences, physics, typing inference, app categories
src/platform/             small interfaces; Windows calls in platform/windows
tests/                    one program per area
tools/                    RobotPreview
```

## Next

Work through the open checks in section 13 of the
[blueprint](docs/PROJECT_BLUEPRINT.md), then publish the first release as
described in [RELEASING.md](docs/RELEASING.md).

To try speaking from a source build, run `scripts\build-whisper.ps1` once in a
Developer PowerShell; `package.ps1` does it by itself.

## Contributing

Contributions are welcome under the project's GPL-3.0 license. See
[CONTRIBUTING.md](CONTRIBUTING.md) for development setup, privacy and
architecture guidelines, testing, and how to submit a pull request. You can also
browse or open issues on
[GitHub](https://github.com/JCDWHIZ/Desktop-companion/issues).

## Licence

[GPL-3.0](LICENSE). You may use, change and share him; if you distribute a
changed version, share its source code under the same licence. Qt is used under
the LGPL-3.0; see [THIRD-PARTY.txt](packaging/THIRD-PARTY.txt).
