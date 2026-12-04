<p align="center">
  <img src="assets/app_icon.png" width="160" alt="Bedrock Injector icon">
</p>

<h1 align="center">Bedrock Injector</h1>

<p align="center">
  A small, portable DLL injector for Minecraft Bedrock Edition.
</p>

---

## Download

Get `BedrockInjector.exe` from the [latest release](https://github.com/ManiacBoy777/bedrock-injector/releases/latest).

## Usage

1. Run `BedrockInjector.exe`.
2. Click **Choose DLL...** and pick a DLL.
3. Click **Inject**.

If Minecraft isn't running, it's launched first and the injector waits for it.

## Features

- Single portable exe — everything embedded, statically linked, no dependencies
- Launches the game automatically when it isn't running

## Build

Requires Visual Studio 2022 Build Tools (MSVC v143, Windows 11 SDK) and CMake.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

Output: `build\Release\BedrockInjector.exe`. `build_injector.ps1` does the same and copies the exe next to the sources; `make_shortcut.ps1` creates a desktop shortcut.

.*
