#include <windows.h>
extern "C" FARPROC __cdecl resolve(unsigned);
// Preserve all incoming registers, including EAX, and align the resolver call.
// Private DX9 entry points are not restricted to ordinary stack-only stdcall.
#define STRING_IMPL(x) #x
#define STRING(x) STRING_IMPL(x)
#if defined(_MSC_VER) && !defined(__clang__)
#define THUNK(index) \
extern "C" void lazy##index(); \
extern "C" { void* target##index=reinterpret_cast<void*>(&lazy##index); } \
extern "C" __declspec(naked) void lazy##index() { \
    __asm pushfd \
    __asm pushad \
    __asm mov ebx, esp \
    __asm and esp, -16 \
    __asm sub esp, 12 \
    __asm push index \
    __asm call resolve \
    __asm mov target##index, eax \
    __asm mov esp, ebx \
    __asm popad \
    __asm popfd \
    __asm jmp dword ptr [target##index] \
} \
extern "C" __declspec(naked) void proxy##index() { __asm jmp dword ptr [target##index] }
#else
#define THUNK(index) \
extern "C" void lazy##index(); \
extern "C" { void* target##index=reinterpret_cast<void*>(&lazy##index); } \
extern "C" __attribute__((naked)) void lazy##index() { __asm__ volatile( \
    "pushfl\n\tpushal\n\tmovl %esp, %ebx\n\tandl $-16, %esp\n\tsubl $12, %esp\n\t" \
    "pushl $" STRING(index) "\n\tcall _resolve\n\tmovl %eax, _target" STRING(index) "\n\t" \
    "movl %ebx, %esp\n\tpopal\n\tpopfl\n\tjmp *_target" STRING(index)); } \
extern "C" __attribute__((naked)) void proxy##index() { __asm__ volatile("jmp *_target" STRING(index)); }
#endif
THUNK(0) THUNK(1) THUNK(2) THUNK(3) THUNK(6) THUNK(7)
THUNK(8) THUNK(9) THUNK(10) THUNK(11) THUNK(12) THUNK(13) THUNK(14) THUNK(15)
THUNK(16) THUNK(17) THUNK(18) THUNK(19) THUNK(20)
