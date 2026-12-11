# flyff-modloader

[Русский](README.ru.md) · [Download](https://github.com/d3ede/flyff-modloader/releases/latest) · [Mod development](docs/MODS.md)

A small C++20 mod loader for **Windows x86 Flyff clients using DirectX 9**. Place its `d3d9.dll` beside `Neuz.exe`; the loader forwards Direct3D calls to the Windows runtime and loads plugins from `mods/`.

## Install

1. Close the game and download the ZIP from [Releases](https://github.com/d3ede/flyff-modloader/releases).
2. Extract it beside `Neuz.exe`. Keep the documentation and license notices.
3. Start the game normally. **The first launch creates an empty `mods/` folder if it does not exist.**
4. Close the game before adding or updating trusted x86 `.asi` / `.dll` mods in that folder.

```text
Game/
├── Neuz.exe
├── d3d9.dll       ← flyff-modloader
└── mods/          ← created automatically; initially empty
```

**The release contains no mods, game files or configuration.** A pre-existing `mods/` folder and its files are preserved. No installation into the game directory happens during a source build.

Only one proxy can occupy the root `d3d9.dll` name. Back up an existing graphics proxy before replacing it. An old proxy placed in `mods/` does not automatically become a compatible graphics mod.

## Loading behavior

- Loads direct regular `.asi` and `.dll` files in one alphabetical sequence, without regard to case. Sorting uses complete filenames: `10-first.asi` precedes `2-second.dll`.
- Skips subfolders, links and other extensions. Paths are resolved beside the loader, independently of the working directory.
- Performs loading outside `DllMain`. DLL entry points run sequentially; background initialization started by mods can overlap. Windows can load dependencies before their own sorted position.
- Keeps successfully loaded modules until exit and continues after a library load error. A crash inside a plugin is not isolated.
- Activates only in `Neuz.exe`. Forwards DX9, Ex and ordinal exports; graphics mods can use the optional [factory-filter ABI](docs/MODS.md), including On12 factory entry points.

There is no hot reload or external process injection. Compatibility depends on the client and installed mods; live-game compatibility with every client or overlay has not been established.

## Diagnostics

Create an empty `flyff-modloader.diagnostics` beside `d3d9.dll` to enable `flyff-modloader.log`. Each line contains a filename, a tab and a Win32 load error (`0` means success). The UTF-8 log is overwritten at launch and limited to 256 KiB. Remove the marker to disable it. The loader uses no network or telemetry.

## Build and verification

Requirements: Windows, PowerShell 7, Node.js (built-in modules only), and LLVM-MinGW **20261104 UCRT i686**.

```powershell
./build.ps1 -Compiler '<toolchain>/bin/i686-w64-mingw32-clang++.exe' -Tests -OutputDirectory build/clean
```

Tests use disposable executables, checking first-launch creation of an empty `mods/`, combined load order, Unicode paths, invalid DLL continuation, forwarding, ordinals and small thread stacks. The PE checker verifies x86, the 23-export ABI and static C++ runtime dependencies. They do not launch or modify an installed game.

Release versions use `f1`, `f2`, `f3`, and so on. To package a clean release from a committed revision:

```powershell
./tools/package-release.ps1 -Compiler '<toolchain>/bin/i686-w64-mingw32-clang++.exe' -Version f1
```

The packaging script builds with tests in a fresh directory, copies an explicit file list, and rejects extra files or mod binaries. Output: a ZIP and SHA-256 checksum under `artifacts/`. CMake 3.24+ is also supported for Windows x86 (`cmake -S . -B build/cmake -A Win32` for MSVC); the documented release build uses PowerShell and LLVM-MinGW.

## License

Project code: [MIT](LICENSE). Notices for the statically linked toolchain runtime are preserved in [licenses/](licenses/). No plugin or game assets are bundled.
