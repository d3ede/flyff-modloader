#pragma once
#include <d3d9.h>
namespace modloader {
using Wrap9 = void (WINAPI*)(IDirect3D9**);
using Wrap9Ex = void (WINAPI*)(IDirect3D9Ex**);
void wrap(IDirect3D9**);
void wrap(IDirect3D9Ex**);
}
