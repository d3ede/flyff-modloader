#include <windows.h>
#include <cassert>
#include <iostream>
unsigned calls=0;
extern "C" __attribute__((naked)) unsigned WINAPI target(unsigned) {
    __asm__ volatile("xorl %ecx, %eax; addl 4(%esp), %eax; ret $4");
}
extern "C" FARPROC __cdecl resolve(unsigned index) {
    assert(index==0);++calls;
    __asm__ volatile("movl $0xdeadbeef, %%ecx" ::: "ecx");
    return reinterpret_cast<FARPROC>(reinterpret_cast<void*>(&target));
}
extern "C" __attribute__((naked)) unsigned probe() {
    __asm__ volatile("movl $0x11223344, %eax; movl $0x12345678, %ecx; pushl $0x55555555; call _proxy0; ret");
}
int main() {
    const unsigned expected=(0x11223344u^0x12345678u)+0x55555555u;
    assert(probe()==expected && calls==1);
    assert(probe()==expected && calls==1);
    std::cout<<"Private-export register ABI, stack cleanup and cached forwarding passed\n";
}
