/* Généré par tools/pe2xrecomp/gen_d3d8_relay.py : ne pas modifier à la main. */
#include "host_d3d8.h"

static void rl_IDirect3D8_RegisterSoftwareDevice(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::RegisterSoftwareDevice", 1);
    void * a1 = (void *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->RegisterSoftwareDevice(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3D8::RegisterSoftwareDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3D8_GetAdapterCount(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::GetAdapterCount", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetAdapterCount(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3D8_GetAdapterIdentifier(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::GetAdapterIdentifier", 3);
    UINT a1 = (UINT)ARG(1);
    DWORD a2 = (DWORD)ARG(2);
    D3DADAPTER_IDENTIFIER8 * a3 = (D3DADAPTER_IDENTIFIER8 *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetAdapterIdentifier(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3D8::GetAdapterIdentifier", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3D8_GetAdapterModeCount(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::GetAdapterModeCount", 1);
    UINT a1 = (UINT)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->GetAdapterModeCount(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3D8_EnumAdapterModes(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::EnumAdapterModes", 3);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    D3DDISPLAYMODE * a3 = (D3DDISPLAYMODE *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->EnumAdapterModes(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3D8::EnumAdapterModes", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3D8_GetAdapterDisplayMode(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::GetAdapterDisplayMode", 2);
    UINT a1 = (UINT)ARG(1);
    D3DDISPLAYMODE * a2 = (D3DDISPLAYMODE *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetAdapterDisplayMode(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3D8::GetAdapterDisplayMode", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3D8_CheckDeviceType(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::CheckDeviceType", 5);
    UINT a1 = (UINT)ARG(1);
    D3DDEVTYPE a2 = (D3DDEVTYPE)ARG(2);
    D3DFORMAT a3 = (D3DFORMAT)ARG(3);
    D3DFORMAT a4 = (D3DFORMAT)ARG(4);
    WINBOOL a5 = (WINBOOL)ARG(5);
    uint32_t r = (uint32_t)self->lpVtbl->CheckDeviceType(self, a1, a2, a3, a4, a5);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3D8::CheckDeviceType", r);
    STDCALL_RET(6, r);
}
static void rl_IDirect3D8_CheckDeviceFormat(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::CheckDeviceFormat", 6);
    UINT a1 = (UINT)ARG(1);
    D3DDEVTYPE a2 = (D3DDEVTYPE)ARG(2);
    D3DFORMAT a3 = (D3DFORMAT)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    D3DRESOURCETYPE a5 = (D3DRESOURCETYPE)ARG(5);
    D3DFORMAT a6 = (D3DFORMAT)ARG(6);
    uint32_t r = (uint32_t)self->lpVtbl->CheckDeviceFormat(self, a1, a2, a3, a4, a5, a6);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3D8::CheckDeviceFormat", r);
    STDCALL_RET(7, r);
}
static void rl_IDirect3D8_CheckDeviceMultiSampleType(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::CheckDeviceMultiSampleType", 5);
    UINT a1 = (UINT)ARG(1);
    D3DDEVTYPE a2 = (D3DDEVTYPE)ARG(2);
    D3DFORMAT a3 = (D3DFORMAT)ARG(3);
    WINBOOL a4 = (WINBOOL)ARG(4);
    D3DMULTISAMPLE_TYPE a5 = (D3DMULTISAMPLE_TYPE)ARG(5);
    uint32_t r = (uint32_t)self->lpVtbl->CheckDeviceMultiSampleType(self, a1, a2, a3, a4, a5);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3D8::CheckDeviceMultiSampleType", r);
    STDCALL_RET(6, r);
}
static void rl_IDirect3D8_CheckDepthStencilMatch(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::CheckDepthStencilMatch", 5);
    UINT a1 = (UINT)ARG(1);
    D3DDEVTYPE a2 = (D3DDEVTYPE)ARG(2);
    D3DFORMAT a3 = (D3DFORMAT)ARG(3);
    D3DFORMAT a4 = (D3DFORMAT)ARG(4);
    D3DFORMAT a5 = (D3DFORMAT)ARG(5);
    uint32_t r = (uint32_t)self->lpVtbl->CheckDepthStencilMatch(self, a1, a2, a3, a4, a5);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3D8::CheckDepthStencilMatch", r);
    STDCALL_RET(6, r);
}
static void rl_IDirect3D8_GetDeviceCaps(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::GetDeviceCaps", 3);
    UINT a1 = (UINT)ARG(1);
    D3DDEVTYPE a2 = (D3DDEVTYPE)ARG(2);
    D3DCAPS8 * a3 = (D3DCAPS8 *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetDeviceCaps(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3D8::GetDeviceCaps", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3D8_GetAdapterMonitor(void) {
    IDirect3D8 *self = (IDirect3D8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3D8::GetAdapterMonitor", 1);
    UINT a1 = (UINT)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->GetAdapterMonitor(self, a1);
    STDCALL_RET(2, r);
}
const HostShim d3d8_methods_IDirect3D8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"RegisterSoftwareDevice", rl_IDirect3D8_RegisterSoftwareDevice},
    {"GetAdapterCount", rl_IDirect3D8_GetAdapterCount},
    {"GetAdapterIdentifier", rl_IDirect3D8_GetAdapterIdentifier},
    {"GetAdapterModeCount", rl_IDirect3D8_GetAdapterModeCount},
    {"EnumAdapterModes", rl_IDirect3D8_EnumAdapterModes},
    {"GetAdapterDisplayMode", rl_IDirect3D8_GetAdapterDisplayMode},
    {"CheckDeviceType", rl_IDirect3D8_CheckDeviceType},
    {"CheckDeviceFormat", rl_IDirect3D8_CheckDeviceFormat},
    {"CheckDeviceMultiSampleType", rl_IDirect3D8_CheckDeviceMultiSampleType},
    {"CheckDepthStencilMatch", rl_IDirect3D8_CheckDepthStencilMatch},
    {"GetDeviceCaps", rl_IDirect3D8_GetDeviceCaps},
    {"GetAdapterMonitor", rl_IDirect3D8_GetAdapterMonitor},
    {"CreateDevice", d3dh_IDirect3D8_CreateDevice},
};
const int d3d8_count_IDirect3D8 = 16;

static void rl_IDirect3DDevice8_TestCooperativeLevel(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::TestCooperativeLevel", 0);
    uint32_t r = (uint32_t)self->lpVtbl->TestCooperativeLevel(self);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::TestCooperativeLevel", r);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DDevice8_GetAvailableTextureMem(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetAvailableTextureMem", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetAvailableTextureMem(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DDevice8_ResourceManagerDiscardBytes(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::ResourceManagerDiscardBytes", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->ResourceManagerDiscardBytes(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::ResourceManagerDiscardBytes", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetDirect3D(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetDirect3D", 1);
    IDirect3D8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDirect3D(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3D8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetDirect3D", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetDeviceCaps(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetDeviceCaps", 1);
    D3DCAPS8 * a1 = (D3DCAPS8 *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetDeviceCaps(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetDeviceCaps", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetDisplayMode(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetDisplayMode", 1);
    D3DDISPLAYMODE * a1 = (D3DDISPLAYMODE *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetDisplayMode(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetDisplayMode", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetCreationParameters(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetCreationParameters", 1);
    D3DDEVICE_CREATION_PARAMETERS * a1 = (D3DDEVICE_CREATION_PARAMETERS *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetCreationParameters(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetCreationParameters", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_SetCursorProperties(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetCursorProperties", 3);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    IDirect3DSurface8 *a3 = (IDirect3DSurface8 *)d3d8_host(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->SetCursorProperties(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetCursorProperties", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_SetCursorPosition(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetCursorPosition", 3);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    DWORD a3 = (DWORD)ARG(3);
    self->lpVtbl->SetCursorPosition(self, a1, a2, a3);
    STDCALL_RET(4, 0);
}
static void rl_IDirect3DDevice8_ShowCursor(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::ShowCursor", 1);
    WINBOOL a1 = (WINBOOL)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->ShowCursor(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_CreateAdditionalSwapChain(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateAdditionalSwapChain", 2);
    D3DPRESENT_PARAMETERS * a1 = (D3DPRESENT_PARAMETERS *)G2H_OR_NULL(ARG(1));
    IDirect3DSwapChain8 *a2 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->CreateAdditionalSwapChain(self, a1, &a2);
    if (ARG(2)) MEM32(ARG(2)) = d3d8_wrap(a2, "IDirect3DSwapChain8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateAdditionalSwapChain", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetBackBuffer(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetBackBuffer", 3);
    UINT a1 = (UINT)ARG(1);
    D3DBACKBUFFER_TYPE a2 = (D3DBACKBUFFER_TYPE)ARG(2);
    IDirect3DSurface8 *a3 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetBackBuffer(self, a1, a2, &a3);
    if (ARG(3)) MEM32(ARG(3)) = d3d8_wrap(a3, "IDirect3DSurface8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetBackBuffer", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_GetRasterStatus(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetRasterStatus", 1);
    D3DRASTER_STATUS * a1 = (D3DRASTER_STATUS *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetRasterStatus(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetRasterStatus", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_SetGammaRamp(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetGammaRamp", 2);
    DWORD a1 = (DWORD)ARG(1);
    const D3DGAMMARAMP * a2 = (const D3DGAMMARAMP *)G2H_OR_NULL(ARG(2));
    self->lpVtbl->SetGammaRamp(self, a1, a2);
    STDCALL_RET(3, 0);
}
static void rl_IDirect3DDevice8_GetGammaRamp(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetGammaRamp", 1);
    D3DGAMMARAMP * a1 = (D3DGAMMARAMP *)G2H_OR_NULL(ARG(1));
    self->lpVtbl->GetGammaRamp(self, a1);
    STDCALL_RET(2, 0);
}
static void rl_IDirect3DDevice8_CreateTexture(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateTexture", 7);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    UINT a3 = (UINT)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    D3DFORMAT a5 = (D3DFORMAT)ARG(5);
    D3DPOOL a6 = (D3DPOOL)ARG(6);
    IDirect3DTexture8 *a7 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->CreateTexture(self, a1, a2, a3, a4, a5, a6, &a7);
    if (ARG(7)) MEM32(ARG(7)) = d3d8_wrap(a7, "IDirect3DTexture8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateTexture", r);
    STDCALL_RET(8, r);
}
static void rl_IDirect3DDevice8_CreateVolumeTexture(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateVolumeTexture", 8);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    UINT a3 = (UINT)ARG(3);
    UINT a4 = (UINT)ARG(4);
    DWORD a5 = (DWORD)ARG(5);
    D3DFORMAT a6 = (D3DFORMAT)ARG(6);
    D3DPOOL a7 = (D3DPOOL)ARG(7);
    IDirect3DVolumeTexture8 *a8 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->CreateVolumeTexture(self, a1, a2, a3, a4, a5, a6, a7, &a8);
    if (ARG(8)) MEM32(ARG(8)) = d3d8_wrap(a8, "IDirect3DVolumeTexture8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateVolumeTexture", r);
    STDCALL_RET(9, r);
}
static void rl_IDirect3DDevice8_CreateCubeTexture(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateCubeTexture", 6);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    DWORD a3 = (DWORD)ARG(3);
    D3DFORMAT a4 = (D3DFORMAT)ARG(4);
    D3DPOOL a5 = (D3DPOOL)ARG(5);
    IDirect3DCubeTexture8 *a6 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->CreateCubeTexture(self, a1, a2, a3, a4, a5, &a6);
    if (ARG(6)) MEM32(ARG(6)) = d3d8_wrap(a6, "IDirect3DCubeTexture8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateCubeTexture", r);
    STDCALL_RET(7, r);
}
static void rl_IDirect3DDevice8_CreateVertexBuffer(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateVertexBuffer", 5);
    UINT a1 = (UINT)ARG(1);
    DWORD a2 = (DWORD)ARG(2);
    DWORD a3 = (DWORD)ARG(3);
    D3DPOOL a4 = (D3DPOOL)ARG(4);
    IDirect3DVertexBuffer8 *a5 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->CreateVertexBuffer(self, a1, a2, a3, a4, &a5);
    if (ARG(5)) MEM32(ARG(5)) = d3d8_wrap(a5, "IDirect3DVertexBuffer8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateVertexBuffer", r);
    STDCALL_RET(6, r);
}
static void rl_IDirect3DDevice8_CreateIndexBuffer(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateIndexBuffer", 5);
    UINT a1 = (UINT)ARG(1);
    DWORD a2 = (DWORD)ARG(2);
    D3DFORMAT a3 = (D3DFORMAT)ARG(3);
    D3DPOOL a4 = (D3DPOOL)ARG(4);
    IDirect3DIndexBuffer8 *a5 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->CreateIndexBuffer(self, a1, a2, a3, a4, &a5);
    if (ARG(5)) MEM32(ARG(5)) = d3d8_wrap(a5, "IDirect3DIndexBuffer8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateIndexBuffer", r);
    STDCALL_RET(6, r);
}
static void rl_IDirect3DDevice8_CreateRenderTarget(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateRenderTarget", 6);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    D3DFORMAT a3 = (D3DFORMAT)ARG(3);
    D3DMULTISAMPLE_TYPE a4 = (D3DMULTISAMPLE_TYPE)ARG(4);
    WINBOOL a5 = (WINBOOL)ARG(5);
    IDirect3DSurface8 *a6 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->CreateRenderTarget(self, a1, a2, a3, a4, a5, &a6);
    if (ARG(6)) MEM32(ARG(6)) = d3d8_wrap(a6, "IDirect3DSurface8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateRenderTarget", r);
    STDCALL_RET(7, r);
}
static void rl_IDirect3DDevice8_CreateDepthStencilSurface(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateDepthStencilSurface", 5);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    D3DFORMAT a3 = (D3DFORMAT)ARG(3);
    D3DMULTISAMPLE_TYPE a4 = (D3DMULTISAMPLE_TYPE)ARG(4);
    IDirect3DSurface8 *a5 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->CreateDepthStencilSurface(self, a1, a2, a3, a4, &a5);
    if (ARG(5)) MEM32(ARG(5)) = d3d8_wrap(a5, "IDirect3DSurface8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateDepthStencilSurface", r);
    STDCALL_RET(6, r);
}
static void rl_IDirect3DDevice8_CreateImageSurface(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateImageSurface", 4);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    D3DFORMAT a3 = (D3DFORMAT)ARG(3);
    IDirect3DSurface8 *a4 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->CreateImageSurface(self, a1, a2, a3, &a4);
    if (ARG(4)) MEM32(ARG(4)) = d3d8_wrap(a4, "IDirect3DSurface8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateImageSurface", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DDevice8_CopyRects(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CopyRects", 5);
    IDirect3DSurface8 *a1 = (IDirect3DSurface8 *)d3d8_host(ARG(1));
    const RECT * a2 = (const RECT *)G2H_OR_NULL(ARG(2));
    UINT a3 = (UINT)ARG(3);
    IDirect3DSurface8 *a4 = (IDirect3DSurface8 *)d3d8_host(ARG(4));
    const POINT * a5 = (const POINT *)G2H_OR_NULL(ARG(5));
    uint32_t r = (uint32_t)self->lpVtbl->CopyRects(self, a1, a2, a3, a4, a5);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CopyRects", r);
    STDCALL_RET(6, r);
}
static void rl_IDirect3DDevice8_UpdateTexture(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::UpdateTexture", 2);
    IDirect3DBaseTexture8 *a1 = (IDirect3DBaseTexture8 *)d3d8_host(ARG(1));
    IDirect3DBaseTexture8 *a2 = (IDirect3DBaseTexture8 *)d3d8_host(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->UpdateTexture(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::UpdateTexture", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetFrontBuffer(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetFrontBuffer", 1);
    IDirect3DSurface8 *a1 = (IDirect3DSurface8 *)d3d8_host(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetFrontBuffer(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetFrontBuffer", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_SetRenderTarget(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetRenderTarget", 2);
    IDirect3DSurface8 *a1 = (IDirect3DSurface8 *)d3d8_host(ARG(1));
    IDirect3DSurface8 *a2 = (IDirect3DSurface8 *)d3d8_host(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->SetRenderTarget(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetRenderTarget", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetRenderTarget(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetRenderTarget", 1);
    IDirect3DSurface8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetRenderTarget(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DSurface8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetRenderTarget", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetDepthStencilSurface(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetDepthStencilSurface", 1);
    IDirect3DSurface8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDepthStencilSurface(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DSurface8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetDepthStencilSurface", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_BeginScene(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::BeginScene", 0);
    uint32_t r = (uint32_t)self->lpVtbl->BeginScene(self);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::BeginScene", r);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DDevice8_EndScene(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::EndScene", 0);
    uint32_t r = (uint32_t)self->lpVtbl->EndScene(self);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::EndScene", r);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DDevice8_Clear(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::Clear", 6);
    DWORD a1 = (DWORD)ARG(1);
    const D3DRECT * a2 = (const D3DRECT *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    D3DCOLOR a4 = (D3DCOLOR)ARG(4);
    float a5; { uint32_t _u = ARG(5); memcpy(&a5, &_u, 4); }
    DWORD a6 = (DWORD)ARG(6);
    uint32_t r = (uint32_t)self->lpVtbl->Clear(self, a1, a2, a3, a4, a5, a6);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::Clear", r);
    STDCALL_RET(7, r);
}
static void rl_IDirect3DDevice8_SetTransform(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetTransform", 2);
    D3DTRANSFORMSTATETYPE a1 = (D3DTRANSFORMSTATETYPE)ARG(1);
    const D3DMATRIX * a2 = (const D3DMATRIX *)G2H_OR_NULL(ARG(2));
    if (g_d3d8_trace) d3d8_trace_matrix(a2);
    uint32_t r = (uint32_t)self->lpVtbl->SetTransform(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetTransform", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetTransform(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetTransform", 2);
    D3DTRANSFORMSTATETYPE a1 = (D3DTRANSFORMSTATETYPE)ARG(1);
    D3DMATRIX * a2 = (D3DMATRIX *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetTransform(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetTransform", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_MultiplyTransform(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::MultiplyTransform", 2);
    D3DTRANSFORMSTATETYPE a1 = (D3DTRANSFORMSTATETYPE)ARG(1);
    const D3DMATRIX * a2 = (const D3DMATRIX *)G2H_OR_NULL(ARG(2));
    if (g_d3d8_trace) d3d8_trace_matrix(a2);
    uint32_t r = (uint32_t)self->lpVtbl->MultiplyTransform(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::MultiplyTransform", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_SetViewport(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetViewport", 1);
    const D3DVIEWPORT8 * a1 = (const D3DVIEWPORT8 *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->SetViewport(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetViewport", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetViewport(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetViewport", 1);
    D3DVIEWPORT8 * a1 = (D3DVIEWPORT8 *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetViewport(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetViewport", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_SetMaterial(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetMaterial", 1);
    const D3DMATERIAL8 * a1 = (const D3DMATERIAL8 *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->SetMaterial(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetMaterial", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetMaterial(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetMaterial", 1);
    D3DMATERIAL8 * a1 = (D3DMATERIAL8 *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetMaterial(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetMaterial", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_SetLight(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetLight", 2);
    DWORD a1 = (DWORD)ARG(1);
    const D3DLIGHT8 * a2 = (const D3DLIGHT8 *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->SetLight(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetLight", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetLight(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetLight", 2);
    DWORD a1 = (DWORD)ARG(1);
    D3DLIGHT8 * a2 = (D3DLIGHT8 *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetLight(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetLight", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_LightEnable(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::LightEnable", 2);
    DWORD a1 = (DWORD)ARG(1);
    WINBOOL a2 = (WINBOOL)ARG(2);
    uint32_t r = (uint32_t)self->lpVtbl->LightEnable(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::LightEnable", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetLightEnable(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetLightEnable", 2);
    DWORD a1 = (DWORD)ARG(1);
    WINBOOL * a2 = (WINBOOL *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetLightEnable(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetLightEnable", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_SetClipPlane(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetClipPlane", 2);
    DWORD a1 = (DWORD)ARG(1);
    const float * a2 = (const float *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->SetClipPlane(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetClipPlane", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetClipPlane(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetClipPlane", 2);
    DWORD a1 = (DWORD)ARG(1);
    float * a2 = (float *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetClipPlane(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetClipPlane", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_SetRenderState(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetRenderState", 2);
    D3DRENDERSTATETYPE a1 = (D3DRENDERSTATETYPE)ARG(1);
    DWORD a2 = (DWORD)ARG(2);
    uint32_t r = (uint32_t)self->lpVtbl->SetRenderState(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetRenderState", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetRenderState(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetRenderState", 2);
    D3DRENDERSTATETYPE a1 = (D3DRENDERSTATETYPE)ARG(1);
    DWORD * a2 = (DWORD *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetRenderState(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetRenderState", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_BeginStateBlock(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::BeginStateBlock", 0);
    uint32_t r = (uint32_t)self->lpVtbl->BeginStateBlock(self);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::BeginStateBlock", r);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DDevice8_EndStateBlock(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::EndStateBlock", 1);
    DWORD * a1 = (DWORD *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->EndStateBlock(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::EndStateBlock", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_ApplyStateBlock(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::ApplyStateBlock", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->ApplyStateBlock(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::ApplyStateBlock", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_CaptureStateBlock(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CaptureStateBlock", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->CaptureStateBlock(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CaptureStateBlock", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_DeleteStateBlock(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::DeleteStateBlock", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->DeleteStateBlock(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DeleteStateBlock", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_CreateStateBlock(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateStateBlock", 2);
    D3DSTATEBLOCKTYPE a1 = (D3DSTATEBLOCKTYPE)ARG(1);
    DWORD * a2 = (DWORD *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->CreateStateBlock(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateStateBlock", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_SetClipStatus(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetClipStatus", 1);
    const D3DCLIPSTATUS8 * a1 = (const D3DCLIPSTATUS8 *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->SetClipStatus(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetClipStatus", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetClipStatus(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetClipStatus", 1);
    D3DCLIPSTATUS8 * a1 = (D3DCLIPSTATUS8 *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetClipStatus(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetClipStatus", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetTexture(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetTexture", 2);
    DWORD a1 = (DWORD)ARG(1);
    IDirect3DBaseTexture8 *a2 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetTexture(self, a1, &a2);
    if (ARG(2)) MEM32(ARG(2)) = d3d8_wrap_basetex(a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetTexture", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_SetTexture(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetTexture", 2);
    DWORD a1 = (DWORD)ARG(1);
    IDirect3DBaseTexture8 *a2 = (IDirect3DBaseTexture8 *)d3d8_host(ARG(2));
    if (g_d3d8_trace) d3d8_trace_texture(ARG(2), (IDirect3DBaseTexture8 *)a2);
    uint32_t r = (uint32_t)self->lpVtbl->SetTexture(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetTexture", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetTextureStageState(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetTextureStageState", 3);
    DWORD a1 = (DWORD)ARG(1);
    D3DTEXTURESTAGESTATETYPE a2 = (D3DTEXTURESTAGESTATETYPE)ARG(2);
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetTextureStageState(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetTextureStageState", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_SetTextureStageState(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetTextureStageState", 3);
    DWORD a1 = (DWORD)ARG(1);
    D3DTEXTURESTAGESTATETYPE a2 = (D3DTEXTURESTAGESTATETYPE)ARG(2);
    DWORD a3 = (DWORD)ARG(3);
    uint32_t r = (uint32_t)self->lpVtbl->SetTextureStageState(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetTextureStageState", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_ValidateDevice(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::ValidateDevice", 1);
    DWORD * a1 = (DWORD *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->ValidateDevice(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::ValidateDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetInfo(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetInfo", 3);
    DWORD a1 = (DWORD)ARG(1);
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    uint32_t r = (uint32_t)self->lpVtbl->GetInfo(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetInfo", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_SetPaletteEntries(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetPaletteEntries", 2);
    UINT a1 = (UINT)ARG(1);
    const PALETTEENTRY * a2 = (const PALETTEENTRY *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->SetPaletteEntries(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetPaletteEntries", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetPaletteEntries(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetPaletteEntries", 2);
    UINT a1 = (UINT)ARG(1);
    PALETTEENTRY * a2 = (PALETTEENTRY *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetPaletteEntries(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetPaletteEntries", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_SetCurrentTexturePalette(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetCurrentTexturePalette", 1);
    UINT a1 = (UINT)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetCurrentTexturePalette(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetCurrentTexturePalette", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetCurrentTexturePalette(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetCurrentTexturePalette", 1);
    UINT * a1 = (UINT *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetCurrentTexturePalette(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetCurrentTexturePalette", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_DrawPrimitive(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    if (d3d8_draw_skip(self, 1)) { STDCALL_RET(4, 0); return; }
    D3D8_TRACEA("IDirect3DDevice8::DrawPrimitive", 3);
    D3DPRIMITIVETYPE a1 = (D3DPRIMITIVETYPE)ARG(1);
    UINT a2 = (UINT)ARG(2);
    UINT a3 = (UINT)ARG(3);
    uint32_t r = (uint32_t)self->lpVtbl->DrawPrimitive(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DrawPrimitive", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_DrawIndexedPrimitive(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    if (d3d8_draw_skip(self, 0)) { STDCALL_RET(6, 0); return; }
    D3D8_TRACEA("IDirect3DDevice8::DrawIndexedPrimitive", 5);
    D3DPRIMITIVETYPE a1 = (D3DPRIMITIVETYPE)ARG(1);
    UINT a2 = (UINT)ARG(2);
    UINT a3 = (UINT)ARG(3);
    UINT a4 = (UINT)ARG(4);
    UINT a5 = (UINT)ARG(5);
    uint32_t r = (uint32_t)self->lpVtbl->DrawIndexedPrimitive(self, a1, a2, a3, a4, a5);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DrawIndexedPrimitive", r);
    STDCALL_RET(6, r);
}
static void rl_IDirect3DDevice8_DrawPrimitiveUP(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    if (d3d8_draw_skip(self, 0)) { STDCALL_RET(5, 0); return; }
    D3D8_TRACEA("IDirect3DDevice8::DrawPrimitiveUP", 4);
    D3DPRIMITIVETYPE a1 = (D3DPRIMITIVETYPE)ARG(1);
    UINT a2 = (UINT)ARG(2);
    const void * a3 = (const void *)G2H_OR_NULL(ARG(3));
    UINT a4 = (UINT)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->DrawPrimitiveUP(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DrawPrimitiveUP", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DDevice8_DrawIndexedPrimitiveUP(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    if (d3d8_draw_skip(self, 0)) { STDCALL_RET(9, 0); return; }
    D3D8_TRACEA("IDirect3DDevice8::DrawIndexedPrimitiveUP", 8);
    D3DPRIMITIVETYPE a1 = (D3DPRIMITIVETYPE)ARG(1);
    UINT a2 = (UINT)ARG(2);
    UINT a3 = (UINT)ARG(3);
    UINT a4 = (UINT)ARG(4);
    const void * a5 = (const void *)G2H_OR_NULL(ARG(5));
    D3DFORMAT a6 = (D3DFORMAT)ARG(6);
    const void * a7 = (const void *)G2H_OR_NULL(ARG(7));
    UINT a8 = (UINT)ARG(8);
    uint32_t r = (uint32_t)self->lpVtbl->DrawIndexedPrimitiveUP(self, a1, a2, a3, a4, a5, a6, a7, a8);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DrawIndexedPrimitiveUP", r);
    STDCALL_RET(9, r);
}
static void rl_IDirect3DDevice8_ProcessVertices(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::ProcessVertices", 5);
    UINT a1 = (UINT)ARG(1);
    UINT a2 = (UINT)ARG(2);
    UINT a3 = (UINT)ARG(3);
    IDirect3DVertexBuffer8 *a4 = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(4));
    DWORD a5 = (DWORD)ARG(5);
    uint32_t r = (uint32_t)self->lpVtbl->ProcessVertices(self, a1, a2, a3, a4, a5);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::ProcessVertices", r);
    STDCALL_RET(6, r);
}
static void rl_IDirect3DDevice8_CreateVertexShader(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreateVertexShader", 4);
    const DWORD * a1 = (const DWORD *)G2H_OR_NULL(ARG(1));
    const DWORD * a2 = (const DWORD *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->CreateVertexShader(self, a1, a2, a3, a4);
    d3d8_note_shader("vs", a1, a2, a3 ? *a3 : 0, (uint32_t)r);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreateVertexShader", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DDevice8_SetVertexShader(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetVertexShader", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetVertexShader(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetVertexShader", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetVertexShader(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetVertexShader", 1);
    DWORD * a1 = (DWORD *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetVertexShader(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetVertexShader", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_DeleteVertexShader(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::DeleteVertexShader", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->DeleteVertexShader(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DeleteVertexShader", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_SetVertexShaderConstant(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetVertexShaderConstant", 3);
    DWORD a1 = (DWORD)ARG(1);
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    if (g_d3d8_trace) d3d8_trace_vsconst(a1, (const float *)a2, a3);
    uint32_t r = (uint32_t)self->lpVtbl->SetVertexShaderConstant(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetVertexShaderConstant", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_GetVertexShaderConstant(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetVertexShaderConstant", 3);
    DWORD a1 = (DWORD)ARG(1);
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    uint32_t r = (uint32_t)self->lpVtbl->GetVertexShaderConstant(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetVertexShaderConstant", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_GetVertexShaderDeclaration(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetVertexShaderDeclaration", 3);
    DWORD a1 = (DWORD)ARG(1);
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetVertexShaderDeclaration(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetVertexShaderDeclaration", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_GetVertexShaderFunction(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetVertexShaderFunction", 3);
    DWORD a1 = (DWORD)ARG(1);
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetVertexShaderFunction(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetVertexShaderFunction", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_SetStreamSource(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetStreamSource", 3);
    UINT a1 = (UINT)ARG(1);
    IDirect3DVertexBuffer8 *a2 = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(2));
    UINT a3 = (UINT)ARG(3);
    if (g_d3d8_trace) d3d8_trace_vb(ARG(2), a2, a3);
    uint32_t r = (uint32_t)self->lpVtbl->SetStreamSource(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetStreamSource", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_GetStreamSource(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetStreamSource", 3);
    UINT a1 = (UINT)ARG(1);
    IDirect3DVertexBuffer8 *a2 = NULL;
    UINT * a3 = (UINT *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetStreamSource(self, a1, &a2, a3);
    if (ARG(2)) MEM32(ARG(2)) = d3d8_wrap(a2, "IDirect3DVertexBuffer8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetStreamSource", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_SetIndices(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetIndices", 2);
    IDirect3DIndexBuffer8 *a1 = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(1));
    UINT a2 = (UINT)ARG(2);
    uint32_t r = (uint32_t)self->lpVtbl->SetIndices(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetIndices", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_GetIndices(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetIndices", 2);
    IDirect3DIndexBuffer8 *a1 = NULL;
    UINT * a2 = (UINT *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetIndices(self, &a1, a2);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DIndexBuffer8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetIndices", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_CreatePixelShader(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::CreatePixelShader", 2);
    const DWORD * a1 = (const DWORD *)G2H_OR_NULL(ARG(1));
    DWORD * a2 = (DWORD *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->CreatePixelShader(self, a1, a2);
    d3d8_note_shader("ps", NULL, a1, a2 ? *a2 : 0, (uint32_t)r);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::CreatePixelShader", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DDevice8_SetPixelShader(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetPixelShader", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetPixelShader(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetPixelShader", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_GetPixelShader(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetPixelShader", 1);
    DWORD * a1 = (DWORD *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetPixelShader(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetPixelShader", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_DeletePixelShader(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::DeletePixelShader", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->DeletePixelShader(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DeletePixelShader", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DDevice8_SetPixelShaderConstant(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::SetPixelShaderConstant", 3);
    DWORD a1 = (DWORD)ARG(1);
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    uint32_t r = (uint32_t)self->lpVtbl->SetPixelShaderConstant(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::SetPixelShaderConstant", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_GetPixelShaderConstant(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetPixelShaderConstant", 3);
    DWORD a1 = (DWORD)ARG(1);
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    uint32_t r = (uint32_t)self->lpVtbl->GetPixelShaderConstant(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetPixelShaderConstant", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_GetPixelShaderFunction(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::GetPixelShaderFunction", 3);
    DWORD a1 = (DWORD)ARG(1);
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPixelShaderFunction(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::GetPixelShaderFunction", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_DrawRectPatch(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    if (d3d8_draw_skip(self, 0)) { STDCALL_RET(4, 0); return; }
    D3D8_TRACEA("IDirect3DDevice8::DrawRectPatch", 3);
    UINT a1 = (UINT)ARG(1);
    const float * a2 = (const float *)G2H_OR_NULL(ARG(2));
    const D3DRECTPATCH_INFO * a3 = (const D3DRECTPATCH_INFO *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->DrawRectPatch(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DrawRectPatch", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_DrawTriPatch(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    if (d3d8_draw_skip(self, 0)) { STDCALL_RET(4, 0); return; }
    D3D8_TRACEA("IDirect3DDevice8::DrawTriPatch", 3);
    UINT a1 = (UINT)ARG(1);
    const float * a2 = (const float *)G2H_OR_NULL(ARG(2));
    const D3DTRIPATCH_INFO * a3 = (const D3DTRIPATCH_INFO *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->DrawTriPatch(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DrawTriPatch", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DDevice8_DeletePatch(void) {
    IDirect3DDevice8 *self = (IDirect3DDevice8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DDevice8::DeletePatch", 1);
    UINT a1 = (UINT)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->DeletePatch(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DDevice8::DeletePatch", r);
    STDCALL_RET(2, r);
}
const HostShim d3d8_methods_IDirect3DDevice8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"TestCooperativeLevel", rl_IDirect3DDevice8_TestCooperativeLevel},
    {"GetAvailableTextureMem", rl_IDirect3DDevice8_GetAvailableTextureMem},
    {"ResourceManagerDiscardBytes", rl_IDirect3DDevice8_ResourceManagerDiscardBytes},
    {"GetDirect3D", rl_IDirect3DDevice8_GetDirect3D},
    {"GetDeviceCaps", rl_IDirect3DDevice8_GetDeviceCaps},
    {"GetDisplayMode", rl_IDirect3DDevice8_GetDisplayMode},
    {"GetCreationParameters", rl_IDirect3DDevice8_GetCreationParameters},
    {"SetCursorProperties", rl_IDirect3DDevice8_SetCursorProperties},
    {"SetCursorPosition", rl_IDirect3DDevice8_SetCursorPosition},
    {"ShowCursor", rl_IDirect3DDevice8_ShowCursor},
    {"CreateAdditionalSwapChain", rl_IDirect3DDevice8_CreateAdditionalSwapChain},
    {"Reset", d3dh_IDirect3DDevice8_Reset},
    {"Present", d3dh_IDirect3DDevice8_Present},
    {"GetBackBuffer", rl_IDirect3DDevice8_GetBackBuffer},
    {"GetRasterStatus", rl_IDirect3DDevice8_GetRasterStatus},
    {"SetGammaRamp", rl_IDirect3DDevice8_SetGammaRamp},
    {"GetGammaRamp", rl_IDirect3DDevice8_GetGammaRamp},
    {"CreateTexture", rl_IDirect3DDevice8_CreateTexture},
    {"CreateVolumeTexture", rl_IDirect3DDevice8_CreateVolumeTexture},
    {"CreateCubeTexture", rl_IDirect3DDevice8_CreateCubeTexture},
    {"CreateVertexBuffer", rl_IDirect3DDevice8_CreateVertexBuffer},
    {"CreateIndexBuffer", rl_IDirect3DDevice8_CreateIndexBuffer},
    {"CreateRenderTarget", rl_IDirect3DDevice8_CreateRenderTarget},
    {"CreateDepthStencilSurface", rl_IDirect3DDevice8_CreateDepthStencilSurface},
    {"CreateImageSurface", rl_IDirect3DDevice8_CreateImageSurface},
    {"CopyRects", rl_IDirect3DDevice8_CopyRects},
    {"UpdateTexture", rl_IDirect3DDevice8_UpdateTexture},
    {"GetFrontBuffer", rl_IDirect3DDevice8_GetFrontBuffer},
    {"SetRenderTarget", rl_IDirect3DDevice8_SetRenderTarget},
    {"GetRenderTarget", rl_IDirect3DDevice8_GetRenderTarget},
    {"GetDepthStencilSurface", rl_IDirect3DDevice8_GetDepthStencilSurface},
    {"BeginScene", rl_IDirect3DDevice8_BeginScene},
    {"EndScene", rl_IDirect3DDevice8_EndScene},
    {"Clear", rl_IDirect3DDevice8_Clear},
    {"SetTransform", rl_IDirect3DDevice8_SetTransform},
    {"GetTransform", rl_IDirect3DDevice8_GetTransform},
    {"MultiplyTransform", rl_IDirect3DDevice8_MultiplyTransform},
    {"SetViewport", rl_IDirect3DDevice8_SetViewport},
    {"GetViewport", rl_IDirect3DDevice8_GetViewport},
    {"SetMaterial", rl_IDirect3DDevice8_SetMaterial},
    {"GetMaterial", rl_IDirect3DDevice8_GetMaterial},
    {"SetLight", rl_IDirect3DDevice8_SetLight},
    {"GetLight", rl_IDirect3DDevice8_GetLight},
    {"LightEnable", rl_IDirect3DDevice8_LightEnable},
    {"GetLightEnable", rl_IDirect3DDevice8_GetLightEnable},
    {"SetClipPlane", rl_IDirect3DDevice8_SetClipPlane},
    {"GetClipPlane", rl_IDirect3DDevice8_GetClipPlane},
    {"SetRenderState", rl_IDirect3DDevice8_SetRenderState},
    {"GetRenderState", rl_IDirect3DDevice8_GetRenderState},
    {"BeginStateBlock", rl_IDirect3DDevice8_BeginStateBlock},
    {"EndStateBlock", rl_IDirect3DDevice8_EndStateBlock},
    {"ApplyStateBlock", rl_IDirect3DDevice8_ApplyStateBlock},
    {"CaptureStateBlock", rl_IDirect3DDevice8_CaptureStateBlock},
    {"DeleteStateBlock", rl_IDirect3DDevice8_DeleteStateBlock},
    {"CreateStateBlock", rl_IDirect3DDevice8_CreateStateBlock},
    {"SetClipStatus", rl_IDirect3DDevice8_SetClipStatus},
    {"GetClipStatus", rl_IDirect3DDevice8_GetClipStatus},
    {"GetTexture", rl_IDirect3DDevice8_GetTexture},
    {"SetTexture", rl_IDirect3DDevice8_SetTexture},
    {"GetTextureStageState", rl_IDirect3DDevice8_GetTextureStageState},
    {"SetTextureStageState", rl_IDirect3DDevice8_SetTextureStageState},
    {"ValidateDevice", rl_IDirect3DDevice8_ValidateDevice},
    {"GetInfo", rl_IDirect3DDevice8_GetInfo},
    {"SetPaletteEntries", rl_IDirect3DDevice8_SetPaletteEntries},
    {"GetPaletteEntries", rl_IDirect3DDevice8_GetPaletteEntries},
    {"SetCurrentTexturePalette", rl_IDirect3DDevice8_SetCurrentTexturePalette},
    {"GetCurrentTexturePalette", rl_IDirect3DDevice8_GetCurrentTexturePalette},
    {"DrawPrimitive", rl_IDirect3DDevice8_DrawPrimitive},
    {"DrawIndexedPrimitive", rl_IDirect3DDevice8_DrawIndexedPrimitive},
    {"DrawPrimitiveUP", rl_IDirect3DDevice8_DrawPrimitiveUP},
    {"DrawIndexedPrimitiveUP", rl_IDirect3DDevice8_DrawIndexedPrimitiveUP},
    {"ProcessVertices", rl_IDirect3DDevice8_ProcessVertices},
    {"CreateVertexShader", rl_IDirect3DDevice8_CreateVertexShader},
    {"SetVertexShader", rl_IDirect3DDevice8_SetVertexShader},
    {"GetVertexShader", rl_IDirect3DDevice8_GetVertexShader},
    {"DeleteVertexShader", rl_IDirect3DDevice8_DeleteVertexShader},
    {"SetVertexShaderConstant", rl_IDirect3DDevice8_SetVertexShaderConstant},
    {"GetVertexShaderConstant", rl_IDirect3DDevice8_GetVertexShaderConstant},
    {"GetVertexShaderDeclaration", rl_IDirect3DDevice8_GetVertexShaderDeclaration},
    {"GetVertexShaderFunction", rl_IDirect3DDevice8_GetVertexShaderFunction},
    {"SetStreamSource", rl_IDirect3DDevice8_SetStreamSource},
    {"GetStreamSource", rl_IDirect3DDevice8_GetStreamSource},
    {"SetIndices", rl_IDirect3DDevice8_SetIndices},
    {"GetIndices", rl_IDirect3DDevice8_GetIndices},
    {"CreatePixelShader", rl_IDirect3DDevice8_CreatePixelShader},
    {"SetPixelShader", rl_IDirect3DDevice8_SetPixelShader},
    {"GetPixelShader", rl_IDirect3DDevice8_GetPixelShader},
    {"DeletePixelShader", rl_IDirect3DDevice8_DeletePixelShader},
    {"SetPixelShaderConstant", rl_IDirect3DDevice8_SetPixelShaderConstant},
    {"GetPixelShaderConstant", rl_IDirect3DDevice8_GetPixelShaderConstant},
    {"GetPixelShaderFunction", rl_IDirect3DDevice8_GetPixelShaderFunction},
    {"DrawRectPatch", rl_IDirect3DDevice8_DrawRectPatch},
    {"DrawTriPatch", rl_IDirect3DDevice8_DrawTriPatch},
    {"DeletePatch", rl_IDirect3DDevice8_DeletePatch},
};
const int d3d8_count_IDirect3DDevice8 = 97;

static void rl_IDirect3DSwapChain8_Present(void) {
    IDirect3DSwapChain8 *self = (IDirect3DSwapChain8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DSwapChain8::Present", 4);
    const RECT * a1 = (const RECT *)G2H_OR_NULL(ARG(1));
    const RECT * a2 = (const RECT *)G2H_OR_NULL(ARG(2));
    HWND a3 = (HWND)ARG(3);
    const RGNDATA * a4 = (const RGNDATA *)G2H_OR_NULL(ARG(4));
    uint32_t r = (uint32_t)self->lpVtbl->Present(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DSwapChain8::Present", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DSwapChain8_GetBackBuffer(void) {
    IDirect3DSwapChain8 *self = (IDirect3DSwapChain8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DSwapChain8::GetBackBuffer", 3);
    UINT a1 = (UINT)ARG(1);
    D3DBACKBUFFER_TYPE a2 = (D3DBACKBUFFER_TYPE)ARG(2);
    IDirect3DSurface8 *a3 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetBackBuffer(self, a1, a2, &a3);
    if (ARG(3)) MEM32(ARG(3)) = d3d8_wrap(a3, "IDirect3DSurface8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DSwapChain8::GetBackBuffer", r);
    STDCALL_RET(4, r);
}
const HostShim d3d8_methods_IDirect3DSwapChain8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"Present", rl_IDirect3DSwapChain8_Present},
    {"GetBackBuffer", rl_IDirect3DSwapChain8_GetBackBuffer},
};
const int d3d8_count_IDirect3DSwapChain8 = 5;

static void rl_IDirect3DResource8_GetDevice(void) {
    IDirect3DResource8 *self = (IDirect3DResource8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DResource8::GetDevice", 1);
    IDirect3DDevice8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDevice(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DDevice8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DResource8::GetDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DResource8_SetPrivateData(void) {
    IDirect3DResource8 *self = (IDirect3DResource8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DResource8::SetPrivateData", 4);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->SetPrivateData(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DResource8::SetPrivateData", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DResource8_GetPrivateData(void) {
    IDirect3DResource8 *self = (IDirect3DResource8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DResource8::GetPrivateData", 3);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPrivateData(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DResource8::GetPrivateData", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DResource8_FreePrivateData(void) {
    IDirect3DResource8 *self = (IDirect3DResource8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DResource8::FreePrivateData", 1);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->FreePrivateData(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DResource8::FreePrivateData", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DResource8_SetPriority(void) {
    IDirect3DResource8 *self = (IDirect3DResource8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DResource8::SetPriority", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetPriority(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DResource8_GetPriority(void) {
    IDirect3DResource8 *self = (IDirect3DResource8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DResource8::GetPriority", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetPriority(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DResource8_PreLoad(void) {
    IDirect3DResource8 *self = (IDirect3DResource8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DResource8::PreLoad", 0);
    self->lpVtbl->PreLoad(self);
    STDCALL_RET(1, 0);
}
static void rl_IDirect3DResource8_GetType(void) {
    IDirect3DResource8 *self = (IDirect3DResource8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DResource8::GetType", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetType(self);
    STDCALL_RET(1, r);
}
const HostShim d3d8_methods_IDirect3DResource8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"GetDevice", rl_IDirect3DResource8_GetDevice},
    {"SetPrivateData", rl_IDirect3DResource8_SetPrivateData},
    {"GetPrivateData", rl_IDirect3DResource8_GetPrivateData},
    {"FreePrivateData", rl_IDirect3DResource8_FreePrivateData},
    {"SetPriority", rl_IDirect3DResource8_SetPriority},
    {"GetPriority", rl_IDirect3DResource8_GetPriority},
    {"PreLoad", rl_IDirect3DResource8_PreLoad},
    {"GetType", rl_IDirect3DResource8_GetType},
};
const int d3d8_count_IDirect3DResource8 = 11;

static void rl_IDirect3DBaseTexture8_GetDevice(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::GetDevice", 1);
    IDirect3DDevice8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDevice(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DDevice8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DBaseTexture8::GetDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DBaseTexture8_SetPrivateData(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::SetPrivateData", 4);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->SetPrivateData(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DBaseTexture8::SetPrivateData", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DBaseTexture8_GetPrivateData(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::GetPrivateData", 3);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPrivateData(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DBaseTexture8::GetPrivateData", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DBaseTexture8_FreePrivateData(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::FreePrivateData", 1);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->FreePrivateData(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DBaseTexture8::FreePrivateData", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DBaseTexture8_SetPriority(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::SetPriority", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetPriority(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DBaseTexture8_GetPriority(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::GetPriority", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetPriority(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DBaseTexture8_PreLoad(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::PreLoad", 0);
    self->lpVtbl->PreLoad(self);
    STDCALL_RET(1, 0);
}
static void rl_IDirect3DBaseTexture8_GetType(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::GetType", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetType(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DBaseTexture8_SetLOD(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::SetLOD", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetLOD(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DBaseTexture8_GetLOD(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::GetLOD", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetLOD(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DBaseTexture8_GetLevelCount(void) {
    IDirect3DBaseTexture8 *self = (IDirect3DBaseTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DBaseTexture8::GetLevelCount", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetLevelCount(self);
    STDCALL_RET(1, r);
}
const HostShim d3d8_methods_IDirect3DBaseTexture8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"GetDevice", rl_IDirect3DBaseTexture8_GetDevice},
    {"SetPrivateData", rl_IDirect3DBaseTexture8_SetPrivateData},
    {"GetPrivateData", rl_IDirect3DBaseTexture8_GetPrivateData},
    {"FreePrivateData", rl_IDirect3DBaseTexture8_FreePrivateData},
    {"SetPriority", rl_IDirect3DBaseTexture8_SetPriority},
    {"GetPriority", rl_IDirect3DBaseTexture8_GetPriority},
    {"PreLoad", rl_IDirect3DBaseTexture8_PreLoad},
    {"GetType", rl_IDirect3DBaseTexture8_GetType},
    {"SetLOD", rl_IDirect3DBaseTexture8_SetLOD},
    {"GetLOD", rl_IDirect3DBaseTexture8_GetLOD},
    {"GetLevelCount", rl_IDirect3DBaseTexture8_GetLevelCount},
};
const int d3d8_count_IDirect3DBaseTexture8 = 14;

static void rl_IDirect3DTexture8_GetDevice(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::GetDevice", 1);
    IDirect3DDevice8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDevice(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DDevice8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DTexture8::GetDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DTexture8_SetPrivateData(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::SetPrivateData", 4);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->SetPrivateData(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DTexture8::SetPrivateData", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DTexture8_GetPrivateData(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::GetPrivateData", 3);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPrivateData(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DTexture8::GetPrivateData", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DTexture8_FreePrivateData(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::FreePrivateData", 1);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->FreePrivateData(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DTexture8::FreePrivateData", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DTexture8_SetPriority(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::SetPriority", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetPriority(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DTexture8_GetPriority(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::GetPriority", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetPriority(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DTexture8_PreLoad(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::PreLoad", 0);
    self->lpVtbl->PreLoad(self);
    STDCALL_RET(1, 0);
}
static void rl_IDirect3DTexture8_GetType(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::GetType", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetType(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DTexture8_SetLOD(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::SetLOD", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetLOD(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DTexture8_GetLOD(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::GetLOD", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetLOD(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DTexture8_GetLevelCount(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::GetLevelCount", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetLevelCount(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DTexture8_GetLevelDesc(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::GetLevelDesc", 2);
    UINT a1 = (UINT)ARG(1);
    D3DSURFACE_DESC * a2 = (D3DSURFACE_DESC *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetLevelDesc(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DTexture8::GetLevelDesc", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DTexture8_GetSurfaceLevel(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::GetSurfaceLevel", 2);
    UINT a1 = (UINT)ARG(1);
    IDirect3DSurface8 *a2 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetSurfaceLevel(self, a1, &a2);
    if (ARG(2)) MEM32(ARG(2)) = d3d8_wrap(a2, "IDirect3DSurface8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DTexture8::GetSurfaceLevel", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DTexture8_AddDirtyRect(void) {
    IDirect3DTexture8 *self = (IDirect3DTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DTexture8::AddDirtyRect", 1);
    const RECT * a1 = (const RECT *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->AddDirtyRect(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DTexture8::AddDirtyRect", r);
    STDCALL_RET(2, r);
}
const HostShim d3d8_methods_IDirect3DTexture8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"GetDevice", rl_IDirect3DTexture8_GetDevice},
    {"SetPrivateData", rl_IDirect3DTexture8_SetPrivateData},
    {"GetPrivateData", rl_IDirect3DTexture8_GetPrivateData},
    {"FreePrivateData", rl_IDirect3DTexture8_FreePrivateData},
    {"SetPriority", rl_IDirect3DTexture8_SetPriority},
    {"GetPriority", rl_IDirect3DTexture8_GetPriority},
    {"PreLoad", rl_IDirect3DTexture8_PreLoad},
    {"GetType", rl_IDirect3DTexture8_GetType},
    {"SetLOD", rl_IDirect3DTexture8_SetLOD},
    {"GetLOD", rl_IDirect3DTexture8_GetLOD},
    {"GetLevelCount", rl_IDirect3DTexture8_GetLevelCount},
    {"GetLevelDesc", rl_IDirect3DTexture8_GetLevelDesc},
    {"GetSurfaceLevel", rl_IDirect3DTexture8_GetSurfaceLevel},
    {"LockRect", d3dh_Texture_LockRect},
    {"UnlockRect", d3dh_Texture_UnlockRect},
    {"AddDirtyRect", rl_IDirect3DTexture8_AddDirtyRect},
};
const int d3d8_count_IDirect3DTexture8 = 19;

static void rl_IDirect3DCubeTexture8_GetDevice(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::GetDevice", 1);
    IDirect3DDevice8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDevice(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DDevice8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DCubeTexture8::GetDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DCubeTexture8_SetPrivateData(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::SetPrivateData", 4);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->SetPrivateData(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DCubeTexture8::SetPrivateData", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DCubeTexture8_GetPrivateData(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::GetPrivateData", 3);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPrivateData(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DCubeTexture8::GetPrivateData", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DCubeTexture8_FreePrivateData(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::FreePrivateData", 1);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->FreePrivateData(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DCubeTexture8::FreePrivateData", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DCubeTexture8_SetPriority(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::SetPriority", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetPriority(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DCubeTexture8_GetPriority(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::GetPriority", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetPriority(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DCubeTexture8_PreLoad(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::PreLoad", 0);
    self->lpVtbl->PreLoad(self);
    STDCALL_RET(1, 0);
}
static void rl_IDirect3DCubeTexture8_GetType(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::GetType", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetType(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DCubeTexture8_SetLOD(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::SetLOD", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetLOD(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DCubeTexture8_GetLOD(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::GetLOD", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetLOD(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DCubeTexture8_GetLevelCount(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::GetLevelCount", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetLevelCount(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DCubeTexture8_GetLevelDesc(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::GetLevelDesc", 2);
    UINT a1 = (UINT)ARG(1);
    D3DSURFACE_DESC * a2 = (D3DSURFACE_DESC *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetLevelDesc(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DCubeTexture8::GetLevelDesc", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DCubeTexture8_GetCubeMapSurface(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::GetCubeMapSurface", 3);
    D3DCUBEMAP_FACES a1 = (D3DCUBEMAP_FACES)ARG(1);
    UINT a2 = (UINT)ARG(2);
    IDirect3DSurface8 *a3 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetCubeMapSurface(self, a1, a2, &a3);
    if (ARG(3)) MEM32(ARG(3)) = d3d8_wrap(a3, "IDirect3DSurface8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DCubeTexture8::GetCubeMapSurface", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DCubeTexture8_AddDirtyRect(void) {
    IDirect3DCubeTexture8 *self = (IDirect3DCubeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DCubeTexture8::AddDirtyRect", 2);
    D3DCUBEMAP_FACES a1 = (D3DCUBEMAP_FACES)ARG(1);
    const RECT * a2 = (const RECT *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->AddDirtyRect(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DCubeTexture8::AddDirtyRect", r);
    STDCALL_RET(3, r);
}
const HostShim d3d8_methods_IDirect3DCubeTexture8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"GetDevice", rl_IDirect3DCubeTexture8_GetDevice},
    {"SetPrivateData", rl_IDirect3DCubeTexture8_SetPrivateData},
    {"GetPrivateData", rl_IDirect3DCubeTexture8_GetPrivateData},
    {"FreePrivateData", rl_IDirect3DCubeTexture8_FreePrivateData},
    {"SetPriority", rl_IDirect3DCubeTexture8_SetPriority},
    {"GetPriority", rl_IDirect3DCubeTexture8_GetPriority},
    {"PreLoad", rl_IDirect3DCubeTexture8_PreLoad},
    {"GetType", rl_IDirect3DCubeTexture8_GetType},
    {"SetLOD", rl_IDirect3DCubeTexture8_SetLOD},
    {"GetLOD", rl_IDirect3DCubeTexture8_GetLOD},
    {"GetLevelCount", rl_IDirect3DCubeTexture8_GetLevelCount},
    {"GetLevelDesc", rl_IDirect3DCubeTexture8_GetLevelDesc},
    {"GetCubeMapSurface", rl_IDirect3DCubeTexture8_GetCubeMapSurface},
    {"LockRect", d3dh_CubeTexture_LockRect},
    {"UnlockRect", d3dh_CubeTexture_UnlockRect},
    {"AddDirtyRect", rl_IDirect3DCubeTexture8_AddDirtyRect},
};
const int d3d8_count_IDirect3DCubeTexture8 = 19;

static void rl_IDirect3DVolumeTexture8_GetDevice(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::GetDevice", 1);
    IDirect3DDevice8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDevice(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DDevice8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolumeTexture8::GetDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DVolumeTexture8_SetPrivateData(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::SetPrivateData", 4);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->SetPrivateData(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolumeTexture8::SetPrivateData", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DVolumeTexture8_GetPrivateData(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::GetPrivateData", 3);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPrivateData(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolumeTexture8::GetPrivateData", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DVolumeTexture8_FreePrivateData(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::FreePrivateData", 1);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->FreePrivateData(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolumeTexture8::FreePrivateData", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DVolumeTexture8_SetPriority(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::SetPriority", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetPriority(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DVolumeTexture8_GetPriority(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::GetPriority", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetPriority(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DVolumeTexture8_PreLoad(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::PreLoad", 0);
    self->lpVtbl->PreLoad(self);
    STDCALL_RET(1, 0);
}
static void rl_IDirect3DVolumeTexture8_GetType(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::GetType", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetType(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DVolumeTexture8_SetLOD(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::SetLOD", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetLOD(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DVolumeTexture8_GetLOD(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::GetLOD", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetLOD(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DVolumeTexture8_GetLevelCount(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::GetLevelCount", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetLevelCount(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DVolumeTexture8_GetLevelDesc(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::GetLevelDesc", 2);
    UINT a1 = (UINT)ARG(1);
    D3DVOLUME_DESC * a2 = (D3DVOLUME_DESC *)G2H_OR_NULL(ARG(2));
    uint32_t r = (uint32_t)self->lpVtbl->GetLevelDesc(self, a1, a2);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolumeTexture8::GetLevelDesc", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DVolumeTexture8_GetVolumeLevel(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::GetVolumeLevel", 2);
    UINT a1 = (UINT)ARG(1);
    IDirect3DVolume8 *a2 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetVolumeLevel(self, a1, &a2);
    if (ARG(2)) MEM32(ARG(2)) = d3d8_wrap(a2, "IDirect3DVolume8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolumeTexture8::GetVolumeLevel", r);
    STDCALL_RET(3, r);
}
static void rl_IDirect3DVolumeTexture8_AddDirtyBox(void) {
    IDirect3DVolumeTexture8 *self = (IDirect3DVolumeTexture8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolumeTexture8::AddDirtyBox", 1);
    const D3DBOX * a1 = (const D3DBOX *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->AddDirtyBox(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolumeTexture8::AddDirtyBox", r);
    STDCALL_RET(2, r);
}
const HostShim d3d8_methods_IDirect3DVolumeTexture8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"GetDevice", rl_IDirect3DVolumeTexture8_GetDevice},
    {"SetPrivateData", rl_IDirect3DVolumeTexture8_SetPrivateData},
    {"GetPrivateData", rl_IDirect3DVolumeTexture8_GetPrivateData},
    {"FreePrivateData", rl_IDirect3DVolumeTexture8_FreePrivateData},
    {"SetPriority", rl_IDirect3DVolumeTexture8_SetPriority},
    {"GetPriority", rl_IDirect3DVolumeTexture8_GetPriority},
    {"PreLoad", rl_IDirect3DVolumeTexture8_PreLoad},
    {"GetType", rl_IDirect3DVolumeTexture8_GetType},
    {"SetLOD", rl_IDirect3DVolumeTexture8_SetLOD},
    {"GetLOD", rl_IDirect3DVolumeTexture8_GetLOD},
    {"GetLevelCount", rl_IDirect3DVolumeTexture8_GetLevelCount},
    {"GetLevelDesc", rl_IDirect3DVolumeTexture8_GetLevelDesc},
    {"GetVolumeLevel", rl_IDirect3DVolumeTexture8_GetVolumeLevel},
    {"LockBox", d3dh_unsupported},
    {"UnlockBox", d3dh_unsupported},
    {"AddDirtyBox", rl_IDirect3DVolumeTexture8_AddDirtyBox},
};
const int d3d8_count_IDirect3DVolumeTexture8 = 19;

static void rl_IDirect3DVertexBuffer8_GetDevice(void) {
    IDirect3DVertexBuffer8 *self = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVertexBuffer8::GetDevice", 1);
    IDirect3DDevice8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDevice(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DDevice8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVertexBuffer8::GetDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DVertexBuffer8_SetPrivateData(void) {
    IDirect3DVertexBuffer8 *self = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVertexBuffer8::SetPrivateData", 4);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->SetPrivateData(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVertexBuffer8::SetPrivateData", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DVertexBuffer8_GetPrivateData(void) {
    IDirect3DVertexBuffer8 *self = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVertexBuffer8::GetPrivateData", 3);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPrivateData(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVertexBuffer8::GetPrivateData", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DVertexBuffer8_FreePrivateData(void) {
    IDirect3DVertexBuffer8 *self = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVertexBuffer8::FreePrivateData", 1);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->FreePrivateData(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVertexBuffer8::FreePrivateData", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DVertexBuffer8_SetPriority(void) {
    IDirect3DVertexBuffer8 *self = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVertexBuffer8::SetPriority", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetPriority(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DVertexBuffer8_GetPriority(void) {
    IDirect3DVertexBuffer8 *self = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVertexBuffer8::GetPriority", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetPriority(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DVertexBuffer8_PreLoad(void) {
    IDirect3DVertexBuffer8 *self = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVertexBuffer8::PreLoad", 0);
    self->lpVtbl->PreLoad(self);
    STDCALL_RET(1, 0);
}
static void rl_IDirect3DVertexBuffer8_GetType(void) {
    IDirect3DVertexBuffer8 *self = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVertexBuffer8::GetType", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetType(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DVertexBuffer8_GetDesc(void) {
    IDirect3DVertexBuffer8 *self = (IDirect3DVertexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVertexBuffer8::GetDesc", 1);
    D3DVERTEXBUFFER_DESC * a1 = (D3DVERTEXBUFFER_DESC *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetDesc(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVertexBuffer8::GetDesc", r);
    STDCALL_RET(2, r);
}
const HostShim d3d8_methods_IDirect3DVertexBuffer8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"GetDevice", rl_IDirect3DVertexBuffer8_GetDevice},
    {"SetPrivateData", rl_IDirect3DVertexBuffer8_SetPrivateData},
    {"GetPrivateData", rl_IDirect3DVertexBuffer8_GetPrivateData},
    {"FreePrivateData", rl_IDirect3DVertexBuffer8_FreePrivateData},
    {"SetPriority", rl_IDirect3DVertexBuffer8_SetPriority},
    {"GetPriority", rl_IDirect3DVertexBuffer8_GetPriority},
    {"PreLoad", rl_IDirect3DVertexBuffer8_PreLoad},
    {"GetType", rl_IDirect3DVertexBuffer8_GetType},
    {"Lock", d3dh_Buffer_Lock},
    {"Unlock", d3dh_Buffer_Unlock},
    {"GetDesc", rl_IDirect3DVertexBuffer8_GetDesc},
};
const int d3d8_count_IDirect3DVertexBuffer8 = 14;

static void rl_IDirect3DIndexBuffer8_GetDevice(void) {
    IDirect3DIndexBuffer8 *self = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DIndexBuffer8::GetDevice", 1);
    IDirect3DDevice8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDevice(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DDevice8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DIndexBuffer8::GetDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DIndexBuffer8_SetPrivateData(void) {
    IDirect3DIndexBuffer8 *self = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DIndexBuffer8::SetPrivateData", 4);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->SetPrivateData(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DIndexBuffer8::SetPrivateData", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DIndexBuffer8_GetPrivateData(void) {
    IDirect3DIndexBuffer8 *self = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DIndexBuffer8::GetPrivateData", 3);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPrivateData(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DIndexBuffer8::GetPrivateData", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DIndexBuffer8_FreePrivateData(void) {
    IDirect3DIndexBuffer8 *self = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DIndexBuffer8::FreePrivateData", 1);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->FreePrivateData(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DIndexBuffer8::FreePrivateData", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DIndexBuffer8_SetPriority(void) {
    IDirect3DIndexBuffer8 *self = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DIndexBuffer8::SetPriority", 1);
    DWORD a1 = (DWORD)ARG(1);
    uint32_t r = (uint32_t)self->lpVtbl->SetPriority(self, a1);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DIndexBuffer8_GetPriority(void) {
    IDirect3DIndexBuffer8 *self = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DIndexBuffer8::GetPriority", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetPriority(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DIndexBuffer8_PreLoad(void) {
    IDirect3DIndexBuffer8 *self = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DIndexBuffer8::PreLoad", 0);
    self->lpVtbl->PreLoad(self);
    STDCALL_RET(1, 0);
}
static void rl_IDirect3DIndexBuffer8_GetType(void) {
    IDirect3DIndexBuffer8 *self = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DIndexBuffer8::GetType", 0);
    uint32_t r = (uint32_t)self->lpVtbl->GetType(self);
    STDCALL_RET(1, r);
}
static void rl_IDirect3DIndexBuffer8_GetDesc(void) {
    IDirect3DIndexBuffer8 *self = (IDirect3DIndexBuffer8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DIndexBuffer8::GetDesc", 1);
    D3DINDEXBUFFER_DESC * a1 = (D3DINDEXBUFFER_DESC *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetDesc(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DIndexBuffer8::GetDesc", r);
    STDCALL_RET(2, r);
}
const HostShim d3d8_methods_IDirect3DIndexBuffer8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"GetDevice", rl_IDirect3DIndexBuffer8_GetDevice},
    {"SetPrivateData", rl_IDirect3DIndexBuffer8_SetPrivateData},
    {"GetPrivateData", rl_IDirect3DIndexBuffer8_GetPrivateData},
    {"FreePrivateData", rl_IDirect3DIndexBuffer8_FreePrivateData},
    {"SetPriority", rl_IDirect3DIndexBuffer8_SetPriority},
    {"GetPriority", rl_IDirect3DIndexBuffer8_GetPriority},
    {"PreLoad", rl_IDirect3DIndexBuffer8_PreLoad},
    {"GetType", rl_IDirect3DIndexBuffer8_GetType},
    {"Lock", d3dh_Buffer_Lock},
    {"Unlock", d3dh_Buffer_Unlock},
    {"GetDesc", rl_IDirect3DIndexBuffer8_GetDesc},
};
const int d3d8_count_IDirect3DIndexBuffer8 = 14;

static void rl_IDirect3DSurface8_GetDevice(void) {
    IDirect3DSurface8 *self = (IDirect3DSurface8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DSurface8::GetDevice", 1);
    IDirect3DDevice8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDevice(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DDevice8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DSurface8::GetDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DSurface8_SetPrivateData(void) {
    IDirect3DSurface8 *self = (IDirect3DSurface8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DSurface8::SetPrivateData", 4);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->SetPrivateData(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DSurface8::SetPrivateData", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DSurface8_GetPrivateData(void) {
    IDirect3DSurface8 *self = (IDirect3DSurface8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DSurface8::GetPrivateData", 3);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPrivateData(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DSurface8::GetPrivateData", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DSurface8_FreePrivateData(void) {
    IDirect3DSurface8 *self = (IDirect3DSurface8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DSurface8::FreePrivateData", 1);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->FreePrivateData(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DSurface8::FreePrivateData", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DSurface8_GetDesc(void) {
    IDirect3DSurface8 *self = (IDirect3DSurface8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DSurface8::GetDesc", 1);
    D3DSURFACE_DESC * a1 = (D3DSURFACE_DESC *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetDesc(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DSurface8::GetDesc", r);
    STDCALL_RET(2, r);
}
const HostShim d3d8_methods_IDirect3DSurface8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"GetDevice", rl_IDirect3DSurface8_GetDevice},
    {"SetPrivateData", rl_IDirect3DSurface8_SetPrivateData},
    {"GetPrivateData", rl_IDirect3DSurface8_GetPrivateData},
    {"FreePrivateData", rl_IDirect3DSurface8_FreePrivateData},
    {"GetContainer", d3dh_unsupported},
    {"GetDesc", rl_IDirect3DSurface8_GetDesc},
    {"LockRect", d3dh_Surface_LockRect},
    {"UnlockRect", d3dh_Surface_UnlockRect},
};
const int d3d8_count_IDirect3DSurface8 = 11;

static void rl_IDirect3DVolume8_GetDevice(void) {
    IDirect3DVolume8 *self = (IDirect3DVolume8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolume8::GetDevice", 1);
    IDirect3DDevice8 *a1 = NULL;
    uint32_t r = (uint32_t)self->lpVtbl->GetDevice(self, &a1);
    if (ARG(1)) MEM32(ARG(1)) = d3d8_wrap(a1, "IDirect3DDevice8");
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolume8::GetDevice", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DVolume8_SetPrivateData(void) {
    IDirect3DVolume8 *self = (IDirect3DVolume8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolume8::SetPrivateData", 4);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    const void * a2 = (const void *)G2H_OR_NULL(ARG(2));
    DWORD a3 = (DWORD)ARG(3);
    DWORD a4 = (DWORD)ARG(4);
    uint32_t r = (uint32_t)self->lpVtbl->SetPrivateData(self, a1, a2, a3, a4);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolume8::SetPrivateData", r);
    STDCALL_RET(5, r);
}
static void rl_IDirect3DVolume8_GetPrivateData(void) {
    IDirect3DVolume8 *self = (IDirect3DVolume8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolume8::GetPrivateData", 3);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    void * a2 = (void *)G2H_OR_NULL(ARG(2));
    DWORD * a3 = (DWORD *)G2H_OR_NULL(ARG(3));
    uint32_t r = (uint32_t)self->lpVtbl->GetPrivateData(self, a1, a2, a3);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolume8::GetPrivateData", r);
    STDCALL_RET(4, r);
}
static void rl_IDirect3DVolume8_FreePrivateData(void) {
    IDirect3DVolume8 *self = (IDirect3DVolume8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolume8::FreePrivateData", 1);
    REFGUID a1 = (REFGUID)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->FreePrivateData(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolume8::FreePrivateData", r);
    STDCALL_RET(2, r);
}
static void rl_IDirect3DVolume8_GetDesc(void) {
    IDirect3DVolume8 *self = (IDirect3DVolume8 *)d3d8_host(ARG(0));
    D3D8_TRACEA("IDirect3DVolume8::GetDesc", 1);
    D3DVOLUME_DESC * a1 = (D3DVOLUME_DESC *)G2H_OR_NULL(ARG(1));
    uint32_t r = (uint32_t)self->lpVtbl->GetDesc(self, a1);
    if ((int32_t)r < 0) D3D8_FAIL("IDirect3DVolume8::GetDesc", r);
    STDCALL_RET(2, r);
}
const HostShim d3d8_methods_IDirect3DVolume8[] = {
    {"QueryInterface", d3dh_QueryInterface},
    {"AddRef", d3dh_AddRef},
    {"Release", d3dh_Release},
    {"GetDevice", rl_IDirect3DVolume8_GetDevice},
    {"SetPrivateData", rl_IDirect3DVolume8_SetPrivateData},
    {"GetPrivateData", rl_IDirect3DVolume8_GetPrivateData},
    {"FreePrivateData", rl_IDirect3DVolume8_FreePrivateData},
    {"GetContainer", d3dh_unsupported},
    {"GetDesc", rl_IDirect3DVolume8_GetDesc},
    {"LockBox", d3dh_unsupported},
    {"UnlockBox", d3dh_unsupported},
};
const int d3d8_count_IDirect3DVolume8 = 11;

const D3D8Iface d3d8_ifaces[] = {
    {"IDirect3D8", d3d8_methods_IDirect3D8, 16, {0x1dd9e8da, 0x1c77, 0x4d40, {0xb0, 0xcf, 0x98, 0xfe, 0xfd, 0xff, 0x95, 0x12}}},
    {"IDirect3DDevice8", d3d8_methods_IDirect3DDevice8, 97, {0x7385e5df, 0x8fe8, 0x41d5, {0x86, 0xb6, 0xd7, 0xb4, 0x85, 0x47, 0xb6, 0xcf}}},
    {"IDirect3DSwapChain8", d3d8_methods_IDirect3DSwapChain8, 5, {0x928c088b, 0x76b9, 0x4c6b, {0xa5, 0x36, 0xa5, 0x90, 0x85, 0x38, 0x76, 0xcd}}},
    {"IDirect3DResource8", d3d8_methods_IDirect3DResource8, 11, {0x1b36bb7b, 0x09b7, 0x410a, {0xb4, 0x45, 0x7d, 0x14, 0x30, 0xd7, 0xb3, 0x3f}}},
    {"IDirect3DBaseTexture8", d3d8_methods_IDirect3DBaseTexture8, 14, {0xb4211cfa, 0x51b9, 0x4a9f, {0xab, 0x78, 0xdb, 0x99, 0xb2, 0xbb, 0x67, 0x8e}}},
    {"IDirect3DTexture8", d3d8_methods_IDirect3DTexture8, 19, {0xe4cdd575, 0x2866, 0x4f01, {0xb1, 0x2e, 0x7e, 0xec, 0xe1, 0xec, 0x93, 0x58}}},
    {"IDirect3DCubeTexture8", d3d8_methods_IDirect3DCubeTexture8, 19, {0x3ee5b968, 0x2aca, 0x4c34, {0x8b, 0xb5, 0x7e, 0x0c, 0x3d, 0x19, 0xb7, 0x50}}},
    {"IDirect3DVolumeTexture8", d3d8_methods_IDirect3DVolumeTexture8, 19, {0x4b8aaafa, 0x140f, 0x42ba, {0x91, 0x31, 0x59, 0x7e, 0xaf, 0xaa, 0x2e, 0xad}}},
    {"IDirect3DVertexBuffer8", d3d8_methods_IDirect3DVertexBuffer8, 14, {0x8aeeeac7, 0x05f9, 0x44d4, {0xb5, 0x91, 0x00, 0x0b, 0x0d, 0xf1, 0xcb, 0x95}}},
    {"IDirect3DIndexBuffer8", d3d8_methods_IDirect3DIndexBuffer8, 14, {0x0e689c9a, 0x053d, 0x44a0, {0x9d, 0x92, 0xdb, 0x0e, 0x3d, 0x75, 0x0f, 0x86}}},
    {"IDirect3DSurface8", d3d8_methods_IDirect3DSurface8, 11, {0xb96eebca, 0xb326, 0x4ea5, {0x88, 0x2f, 0x2f, 0xf5, 0xba, 0xe0, 0x21, 0xdd}}},
    {"IDirect3DVolume8", d3d8_methods_IDirect3DVolume8, 11, {0xbd7349f5, 0x14f1, 0x42e4, {0x9c, 0x79, 0x97, 0x23, 0x80, 0xdb, 0x40, 0xc0}}},
};
const int d3d8_iface_count = 12;
