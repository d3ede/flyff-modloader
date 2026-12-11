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

## Automatic mod updates (current source)

This feature is **not included in the published f1 release**. In the current source, mods can opt in through an optional update export; other mods keep working unchanged. Updates are off by default. Create an empty `flyff-modloader.updates` beside `Neuz.exe` to enable updates for enrolled mods. To exclude one, create `mods/<complete filename>.updates-disabled`, for example `mods/Example.dll.updates-disabled`.

Checks and downloads run in the background. Downloads require HTTPS, the declared size and SHA-256, and an x86 DLL. A prepared update replaces only its matching mod on a subsequent launch, before loading it. Settings and unrelated files stay in place. The previous binary is retained, and a LoadLibrary failure triggers restoration and retry of that binary. A crash inside a mod cannot be isolated. The loader itself is not updated by this mechanism.

Removing the global marker also stops installation of cached updates. See the [publisher protocol, limits and recovery instructions](docs/UPDATES.md). The initial implementation updates one mod DLL/ASI; changes to resources or notices require a manual package update.

## Diagnostics

Create an empty `flyff-modloader.diagnostics` beside `d3d9.dll` to enable `flyff-modloader.log`. Each line contains a filename, a tab and a Win32 load error (`0` means success). The UTF-8 log is overwritten at launch and limited to 256 KiB. Remove the marker to disable it. No telemetry is added. Network requests are made only for the optional updates described above.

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
