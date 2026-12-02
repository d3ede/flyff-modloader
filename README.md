# flyff-modloader

C++20 `d3d9.dll` proxy for 32-bit Windows Flyff (`Neuz.exe`). Forwards Direct3D 9 to the Windows system runtime, including Ex and ordinal exports. Does not wrap devices or modify rendering itself. Graphics mods can filter factories through the [optional ABI](docs/MODS.md).

At process startup a worker creates `mods/` next to the proxy and loads every direct regular `.asi` / `.dll` file, in one combined alphabetical order, case-insensitive ordinal comparison of the complete filenames. Extensions are case-insensitive; sorting is lexical (`10` before `2`), not natural. Subfolders, links and other extensions are skipped. Uses absolute paths, independent of the working directory. Successful modules remain loaded until exit; a load failure continues to the next file. A plugin crash is not isolated.

Loading happens outside `DllMain`. DLL entry points run sequentially; plugins' own background initialization can overlap. Windows resolves dependencies before their parent, so dependencies can load earlier than their own sorted entry. Dependencies are searched in the plugin directory, application directory and Windows system directory; the global DLL search path is unchanged. No hot reload, external process injector, anti-cheat bypass or general client compatibility guarantee is provided.

## Build and checks

Windows, PowerShell 7, Node.js (built-in modules only), LLVM-MinGW `20261104` UCRT i686:

```powershell
./build.ps1 -Compiler '<toolchain>/bin/i686-w64-mingw32-clang++.exe' -Tests
```

Output: `dist/d3d9.dll`, `dist/mods/` and documentation. No game installation is modified. Tests launch disposable `Neuz.exe` fixtures under `build/`, checking real DX9/Ex forwarding, all ordinal exports, automatic directory creation, combined order, Unicode paths, invalid DLL continuation, ignored entries and inactivity in another process name. PE checks verify x86, exports and runtime dependencies.

CMake 3.24+ also builds the proxy with a Windows x86 C++20 toolchain (`cmake -S . -B build/cmake -A Win32` for MSVC, then `cmake --build build/cmake --config Release`). The tested command is the PowerShell build above.

## Install

Close the game. Place `d3d9.dll` next to `Neuz.exe`; place x86 plugins in `mods/`. The folder is also created automatically on startup. Only `Neuz.exe` activates mod loading. Copy only trusted plugins. Keep plugins' required licenses and resources.

Only one proxy can own the name `d3d9.dll`. An existing FENB, ReShade or other graphics proxy must not be overwritten inadvertently. Proxy chaining is not implemented; placing a proxy in `mods/` does not establish a graphics forwarding chain. This project has not been verified alongside those proxies in the game.

For FTools use the adapted `FTools.dll` in `mods/`, with its `LICENSE` and `licenses/` notices. Do not copy its `version.dll`; remove only a legacy startup loader confirmed to belong to FTools, and remove the old root FTools DLL when migrating. FTools settings stay in `%LOCALAPPDATA%/FTools/`. Use F10 after entering the world. The legacy FTools automatic installer is disabled in this layout; replace `mods/FTools.dll` manually while the game is closed, using a build with modloader support.

For optional startup diagnostics create an empty `flyff-modloader.diagnostics` next to the proxy. The next launch writes `flyff-modloader.log` (UTF-8, overwritten each launch, bounded to 256 KiB): filename, tab, Win32 load error (`0` means success). Delete the marker to disable diagnostics. No network or telemetry.

The adapted FENB build belongs in `mods/FENB.dll`; keep its `LICENSES.txt`, existing `FENB.ini` and `FENB-presets/` in the game root. The loader invokes its optional DX9/Ex factory filters after all mods have loaded, including for On12 factories. This startup barrier prevents the first game device from bypassing the graphics mod. Old FENB proxy builds cannot be converted by renaming. In modloader builds use manual FENB updates while the game is closed; the legacy automatic installer is disabled. See [the mod contract](docs/MODS.md) for ownership, reentrancy and initialization rules.

Source and history are independent of FENB and FTools. Generated binaries and bundled plugins are ignored and are not committed. No release has been published.

Private-export forwarding preserves incoming registers and aligned resolver calls, then uses a cached tail jump. Tests also create a thread with a small reserved stack to catch driver-thread initialization regressions.

## FENB integration check

After building both projects, run the disposable real-module test (FTools is optional):

```powershell
./tools/check-graphics-mod.ps1 -Compiler '<toolchain>/bin/i686-w64-mingw32-clang++.exe' -GraphicsMod '<FENB.dll>' -FTools '<FTools.dll>'
```

It checks FENB's filters inside the chain, DX9/Ex devices, COM identity, Present and Reset. An audit fixture accounts for outer Windows compatibility wrappers. All configuration and binaries are copied into a fresh build directory; the installed game is untouched. This does not establish live-game or all-overlay compatibility.
