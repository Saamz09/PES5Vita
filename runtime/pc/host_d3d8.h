/* Relais Direct3D 8 : le code traduit de PES5 parle à des objets COM fabriqués par
 * l'hôte dans la mémoire du jeu ; chaque méthode est relayée vers le vrai objet de
 * d3d8.dll (Windows). Voir docs/runtime-pc.md.
 *
 * Objet du jeu : [table de méthodes][pointeur hôte du vrai objet][WrapInfo* hôte]. */
#ifndef HOST_D3D8_H
#define HOST_D3D8_H

#include "host.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d8.h>

typedef struct {
    const char *name;
    const HostShim *methods;
    int count;
    GUID iid;
} D3D8Iface;

extern const D3D8Iface d3d8_ifaces[];
extern const int d3d8_iface_count;
extern int g_d3d8_trace;

void    *d3d8_host(uint32_t guest);                 /* objet du jeu -> vrai objet (NULL si 0) */
uint32_t d3d8_wrap(void *host, const char *iface);  /* vrai objet -> objet du jeu (créé au besoin) */
uint32_t d3d8_wrap_basetex(void *host);             /* idem, type déduit de GetType() */
void     d3d8_fail(const char *what, uint32_t hr);

#define D3D8_TRACE(n) do { if (g_d3d8_trace) host_log("  d3d %s", (n)); } while (0)
#define D3D8_TRACEA(n, nargs) do { if (g_d3d8_trace) d3d8_trace_args((n), (nargs)); } while (0)
#define D3D8_FAIL(n, r) d3d8_fail((n), (r))

/* Diagnostic (PES5_TRACE_D3D, PES5_TRACE_D3D_FRAME, PES5_SKIP_DRAW) */
void d3d8_trace_args(const char *name, int nargs);
void d3d8_trace_texture(uint32_t guest, IDirect3DBaseTexture8 *t);
void d3d8_trace_matrix(const D3DMATRIX *m);
int  d3d8_draw_skip(IDirect3DDevice8 *dev, int non_indexed);
void d3d8_trace_vsconst(DWORD reg, const float *data, DWORD count);
void d3d8_trace_vb(uint32_t guest, IDirect3DVertexBuffer8 *vb, UINT stride);
void d3d8_note_shader(const char *kind, const DWORD *decl, const DWORD *code, DWORD handle, uint32_t hr);

/* Méthodes écrites à la main (host_d3d8.c) */
void d3dh_QueryInterface(void);
void d3dh_AddRef(void);
void d3dh_Release(void);
void d3dh_IDirect3D8_CreateDevice(void);
void d3dh_IDirect3DDevice8_Reset(void);
void d3dh_IDirect3DDevice8_Present(void);
void d3dh_Buffer_Lock(void);
void d3dh_Buffer_Unlock(void);
void d3dh_Texture_LockRect(void);
void d3dh_Texture_UnlockRect(void);
void d3dh_CubeTexture_LockRect(void);
void d3dh_CubeTexture_UnlockRect(void);
void d3dh_Surface_LockRect(void);
void d3dh_Surface_UnlockRect(void);
void d3dh_unsupported(void);

#endif
