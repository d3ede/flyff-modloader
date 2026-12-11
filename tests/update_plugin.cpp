#include "flyff_mod_updates.h"
#include <cwchar>
extern "C" __declspec(dllexport) BOOL WINAPI FlyffMod_GetUpdateInfo(FlyffModUpdateInfoV1* info){
    if(!info||info->size!=sizeof *info||info->abi!=FLYFF_MOD_UPDATE_ABI_V1)return FALSE;
    info->build=17;std::wcscpy(info->manifestUrl,L"https://example.invalid/mod/update.ini");return TRUE;
}
BOOL WINAPI DllMain(HINSTANCE,DWORD,LPVOID){return TRUE;}
