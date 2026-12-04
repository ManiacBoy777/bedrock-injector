<p align="center">
  <img src="assets/app_icon.png" width="160" alt="Bedrock Injector icon">
</p>

<h1 align="center">Bedrock Injector</h1>

<p align="center">
  A tiny, self-contained DLL injector for Minecraft Bedrock Edition,<br>
  styled after the Bedrock Launcher.
</p>

---

## About

Bedrock Injector loads a DLL of your choice into Minecraft Bedrock Edition (the Windows UWP app). It looks and feels like the Bedrock Launcher's Play screen — key art background, Minecraft Ten type, and the big green button — because it uses the launcher's own art and button textures.

Everything is packed into a single portable `.exe`: no installer, no sidecar files, no runtime dependencies. Copy it anywhere and run it.

## Download

Grab `BedrockInjector.exe` from the [latest release](https://github.com/ManiacBoy777/bedrock-injector/releases/latest). Windows 10/11, x64.

## Usage

1. Run `BedrockInjector.exe`.
2. Click **Choose DLL...** and pick the DLL to inject.
3. Click **Inject**.

If Minecraft isn't running yet, the injector launches it first, waits for the game process to appear, and then injects. The status line under the panel shows whether Minecraft is currently running.

The window is borderless: drag it by any empty area, and close it with the floating ✕ in the top-right corner.

## Features

- **One file, fully portable** — art, fonts, and icon are embedded resources; the C runtime is statically linked (`/MT`), so the exe imports only Windows system DLLs.
- **Authentic launcher styling** — real Play-button textures, logo, and key art from the Bedrock Launcher, rendered with GDI+.
- **Launch + inject in one click** — starts the game via its app ID if needed, with a ~90 second wait for the process.
- **Custom icon** — a pixel-art syringe injecting a bedrock block, with a transparent background, embedded at every standard Windows icon size (16–256 px).

## Build from source

Requirements: Windows 10/11, Visual Studio 2022 Build Tools (MSVC v143 + Windows 11 SDK), and CMake.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

The executable lands in `build\Release\BedrockInjector.exe`. Alternatively, `build_injector.ps1` runs the same build and copies the result next to the sources, and `register_and_start.ps1` registers that build as the `MuseBuildBedrockInjector` scheduled task (interactive session) and starts it. `make_shortcut.ps1` creates a desktop shortcut.

## Project layout

| Path | Purpose |
| --- | --- |
| `BedrockInjector.cpp` | The whole application — window, painting, injection |
| `BedrockInjector.rc` | Embedded resources (art, fonts, app icon) |
| `bedrock-injector.manifest` | App manifest (PerMonitorV2 DPI awareness) |
| `CMakeLists.txt` | Build definition |
| `assets/` | Launcher art, fonts, `app.ico`, and the icon master `app_icon.png` |
| `make_icon.py` | Rebuilds `app.ico` from the icon art (background knockout + multi-size ICO) |
| `build_injector.ps1` | Build + stage the exe |
| `register_and_start.ps1` | Register/run the build as a scheduled task |
| `make_shortcut.ps1` | Create the desktop shortcut |
| `ref/` | Bedrock Launcher XAML the styling was matched against |

## How it works

- **Injection** — classic `LoadLibrary` remote-thread injection: `OpenProcess` → `VirtualAllocEx` → `WriteProcessMemory` (the DLL path) → `CreateRemoteThread` on `LoadLibraryW`.
- **Game launch** — the game is a packaged UWP app, so it's launched through the shell AppsFolder with its app ID (`Microsoft.MinecraftUWP_8wekyb3d8bbwe!Game`); the injector then polls for `Minecraft.Windows.exe`.
- **Assets** — images and fonts are compiled into the exe as `RCDATA` resources and loaded in memory at startup; the app icon is a standard `ICON` resource (`IDI_APPICON`) and is also set as the window class icon.

## Credits

Visual assets (key art, button textures, logo, Minecraft Ten and Noto Sans fonts) come from the [Bedrock Launcher](https://github.com/BedrockLauncher/BedrockLauncher) project and are used for styling only. The syringe-and-bedrock icon was created for this project.

*Not affiliated with Mojang or Microsoft.*
