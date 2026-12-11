# Mod interface (ABI v1)

Build native C++20 Windows x86 DLLs or ASI files and put them directly in `mods/`.
Only the loader is named game-root `d3d9.dll`. A normal mod needs no special
exports: Windows runs its `DllMain` on sequential `LoadLibraryExW` calls. Keep
that entry point minimal; use deferred work for substantial initialization.
Do not wait for another thread, load libraries or create Direct3D objects there.
Dependencies may load before their parent's alphabetic position.

Graphics mods may export these exact undecorated names with C linkage:

```cpp
extern "C" void WINAPI FlyffMod_WrapDirect3D9(IDirect3D9** factory);
extern "C" void WINAPI FlyffMod_WrapDirect3D9Ex(IDirect3D9Ex** factory);
```

The pointer contains one owned reference returned by the real Windows runtime.
The callback may replace it with a wrapper owning that reference; preserve a
non-null interface, COM identity, QueryInterface, reference counts and method
calling conventions. Return without throwing. Factory failure bypasses filters.
Callbacks run in the same combined alphabetical order as module loading; each
sees the result of the preceding callback. Device/resource wrapping belongs to
the graphics mod. Both `Direct3DCreate9` and `Direct3DCreate9On12` use the first
filter; their Ex variants use the second. Other system exports remain forwarded.

Before a successful game-facing factory is returned, the caller waits until
the initial mod scan finishes, closing the race with early device creation.
Do not block mod initialization waiting for the main/render thread. Factories
created on the loader worker or recursively from a filter use the system result
without filtering, so initialization cannot wait on itself. This is a startup
barrier, not a graphics-hook system or a hot-reload API. A hanging or crashing
mod can block or terminate the process; plugins are not sandboxed.

FENB's adapted `FENB.dll` implements these filters and reuses its COM wrappers.
FTools uses ordinary DLL loading and its own deferred world-readiness worker.
Preserve settings and input behavior in each owning project. Default FENB data
(`FENB.ini`, custom `FENB-presets/`) stays in the game root; FTools retains its
existing LocalAppData storage. Keep required notices with distributed mods.

When extending the interface, document compatibility, run loader startup/order
tests and the affected mod's native tests, then test the combined DX9/Ex device
chain in a disposable directory. Never use a real installation as test data.

## Optional updates

Mods may separately enroll in the [optional update protocol](UPDATES.md) using the public header in include/flyff_mod_updates.h. This is independent of graphics filtering and is not included in the published f1 loader. Existing mods need no changes unless they want managed updates.
