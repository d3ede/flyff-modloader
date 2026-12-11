#pragma once
#include <windows.h>
#include <stdint.h>

/* Optional mod export. Called outside DllMain, on the loader worker.
   Fill the caller-owned structure without networking or blocking. */
#define FLYFF_MOD_UPDATE_ABI_V1 1u
typedef struct FlyffModUpdateInfoV1 {
    uint32_t size;
    uint32_t abi;
    uint64_t build; /* Monotonically increasing positive integer, not a version string. */
    wchar_t manifestUrl[2048]; /* NUL-terminated ASCII HTTPS URL. */
} FlyffModUpdateInfoV1;
typedef BOOL (WINAPI *FlyffModGetUpdateInfoV1)(FlyffModUpdateInfoV1* info);
/* Implement: extern "C" __declspec(dllexport)
   BOOL WINAPI FlyffMod_GetUpdateInfo(FlyffModUpdateInfoV1* info); */
#ifdef __cplusplus
static_assert(sizeof(FlyffModUpdateInfoV1)==4112, "Unexpected update ABI layout");
#endif
