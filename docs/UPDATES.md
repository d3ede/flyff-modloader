# Optional mod updates (ABI v1)

This feature is implemented in the current source; it is not part of the published f1 loader. Mods without the export below continue loading normally. Adopting it does not change the graphics factory-filter ABI or the loader's 23 Direct3D exports.

## User controls

Updates are disabled by default. To enable them, create an empty `flyff-modloader.updates` beside the game's `Neuz.exe` and loader `d3d9.dll`. A mod must also explicitly enroll through its own DLL export. No marker or no enrolled mods means no update network requests. There is no separate updater process or service.

To exclude one mod, create an empty file named after its complete filename plus `.updates-disabled`, for example `mods/Example.dll.updates-disabled`. This blocks downloading and applying cached updates for that mod. Removing the global marker also blocks both. An already running download may finish its HTTP request, but the worker checks the controls again before staging its result. Restart the game to change enrollment or apply a staged update; there is no hot reload.

Checks and downloads run once per launch on a background worker after mod loading. Network operations do not run in DllMain or on the render thread. A downloaded update is installed in a pre-pass before any mod is loaded on a subsequent launch, so an early dependency load cannot prevent its update. A module already loaded by external code is skipped. Settings and unrelated files are not updated. The root loader does not update itself.

## Mod export

Include [`include/flyff_mod_updates.h`](../include/flyff_mod_updates.h) and export the **undecorated** name `FlyffMod_GetUpdateInfo`. For x86, use a `.def` file or the toolchain's export-name controls to remove stdcall decoration.

```cpp
#include <flyff_mod_updates.h>
#include <cwchar>

extern "C" __declspec(dllexport)
BOOL WINAPI FlyffMod_GetUpdateInfo(FlyffModUpdateInfoV1* info) {
    if (!info || info->size != sizeof(*info) ||
        info->abi != FLYFF_MOD_UPDATE_ABI_V1) return FALSE;
    info->build = 42;
    std::wcscpy(info->manifestUrl,
        L"https://example.org/my-mod/update.ini");
    return TRUE;
}
```

The caller initializes `size` and `abi` and owns the structure. Fill only its fields, keep both identifiers unchanged and return promptly without throwing, networking, graphics initialization or waiting for the main thread. The loader calls this export on its loading worker after LoadLibrary has returned, outside DllMain. Returning FALSE declines new checks. Keep the descriptor stable for a given binary; user opt-out for already cached updates must use the marker files described above. Existing DLLs/ASI files need no new export unless they want this feature.

`build` is a positive, monotonically increasing 64-bit release counter. It is independent of public version labels such as `1.2a` or `t3`. Increase it in each downloadable mod build and publish a manifest with the same counter. There is no version-string comparison, downgrade or same-build replacement.

## Publisher manifest

Serve an ASCII, LF or CRLF text file over HTTPS, with exactly these five keys:

```ini
format=1
build=43
size=123456
url=https://example.org/my-mod/releases/Example.dll
sha256=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef
```

The shown size and hash are placeholders. Publish the exact byte count and SHA-256 of the final x86 DLL/ASI, not a ZIP. Upload the immutable binary first, then update the manifest. The manifest URL in the installed mod identifies the publisher the user trusts; TLS authenticates the server and SHA-256 verifies content integrity. The hash is not an independent publisher signature. Keep the HTTPS endpoint/account under the same release controls as the mod itself.

Only ASCII HTTPS URLs on port 443 are accepted, with no userinfo, fragments, whitespace or backslashes. Up to five redirects are followed, each requiring HTTPS; normal Windows certificate verification stays enabled. HTTP authentication and cookies are disabled. Windows' default WinHTTP proxy configuration is used. Network requests expose the usual connection information to the selected publisher, such as the client IP and updater user-agent; no telemetry is added.

Limits: 2,047 URL characters, 8 KiB manifest, 64 MiB binary, 64 enrolled mods, three-second individual WinHTTP operation timeouts, a 60-second response budget checked between operations and a three-minute worker scheduling budget. The last response can complete after the scheduling budget. Checks are sequential; failures skip that mod. Duplicate or unknown keys, invalid integers, malformed PE files, wrong architecture, wrong size or hash are rejected.

This protocol updates **one existing mod DLL/ASI only**; multiple mods are not one atomic transaction. Resource, configuration, notice or dependent-DLL changes require a separate manual package update. Authors must offer through this channel only builds compatible with the user's existing resources and notices; otherwise return FALSE or withhold the manifest update. It never writes game executables or the root `d3d9.dll`.

## Local state, recovery and rollback

State is kept under `mods/.updates/<complete mod filename>/`. This subdirectory is never scanned as a mod directory. A process-exclusive filesystem lock serializes update operations between clients. A client unable to acquire the lock still loads its mods without updater activity.

- `candidate.bin` and `pending.ini`: a flushed, verified download and its original/replacement hashes. No loaded DLL is overwritten by the network worker.
- `previous.dll`: the single immediately preceding binary, retained after installation. `previous.next` is temporary transaction recovery data, promoted after the swap.
- `rejected.sha256`: a replacement that failed LoadLibrary and was rolled back; the same hash is not downloaded repeatedly.

The next launch rechecks controls, paths, original hash and candidate integrity, writes a verified backup, then renames the candidate over the existing DLL on the same volume. State records allow recovery if the process stops between replacement and backup promotion. Short-lived sharing locks are retried for at most 475 ms; a persistently locked target is left unchanged for a later attempt. A manual change to the installed binary invalidates its staged replacement. Links/reparse points in update paths are refused.

If the new DLL fails LoadLibrary, the loader restores the previous binary and retries it. This cannot isolate a crash or detect a semantic bug inside an otherwise loadable mod. For a manual rollback: close all clients, disable updates for the mod, and copy its `previous.dll` over the matching file in `mods/`. Keep user configuration intact. For a corrupt cache, close all clients and remove only that mod's state subdirectory; do not remove its configuration or the mod itself.

Failures also emit a bounded per-operation message to OutputDebugString, without a persistent diagnostic log unless the existing loader diagnostics are enabled for module-load results.

## Verification

`build.ps1 -Tests` runs deterministic, offline tests with injected HTTP responses, using disposable directories. They cover opt-out/no-network behavior, the descriptor ABI, strict manifest/URL/PE/hash validation, background staging, restart-time installation, one-generation backup retention, manual changes, corrupt caches, target locks, interrupted transactions and actual LoadLibrary-failure rollback. Startup/ordering/Unicode/DX9 checks remain enabled. Live-game behavior still needs verification on the target client.

For an optional live transport check, first run the normal offline build, then run its `build/mod-contract-tests.exe` with a **new disposable output directory**, the paths to `build/fixture.dll`, `build/update-plugin.dll`, `build/failing-mod.dll`, and `--network`. This checks the public repository API, GitHub release-asset HTTPS redirects, published archive SHA-256 and response-size rejection. The downloaded archive is never executed. It is separate from the deterministic offline suite.
