/* DirectX.h - Minimal DirectDraw4 and DirectInput COM/vtable definitions. */
#ifndef CI_DIRECTX_H
#define CI_DIRECTX_H

#include <windows.h>
#include <ddraw.h>

/* ---- DirectDraw 4 COM vtable wrappers ---------------------------------- */

typedef struct CIDirectDraw4 CIDirectDraw4;
typedef struct CIDirectDrawSurface4 CIDirectDrawSurface4;
typedef struct CIDirectDrawClipper CIDirectDrawClipper;
typedef struct IDirectDrawPalette IDirectDrawPalette;

typedef struct CCIDirectDraw4Vtbl
{
  HRESULT (__stdcall *QueryInterface)(void *, const void *, void **);
  DWORD   (__stdcall *AddRef)(void *);
  DWORD   (__stdcall *Release)(void *);
  HRESULT (__stdcall *Compact)(void *);
  HRESULT (__stdcall *CreateClipper)(void *, DWORD, CIDirectDrawClipper **, void *);
  HRESULT (__stdcall *CreatePalette)(void *, DWORD, void *, IDirectDrawPalette **, void *);
  HRESULT (__stdcall *CreateSurface)(void *, DDSURFACEDESC2 *, CIDirectDrawSurface4 **, void *);
  HRESULT (__stdcall *DuplicateSurface)(void *, CIDirectDrawSurface4 *, CIDirectDrawSurface4 **);
  HRESULT (__stdcall *EnumDisplayModes)(void *, DWORD, DDSURFACEDESC2 *, void *, void *);
  HRESULT (__stdcall *EnumSurfaces)(void *, DWORD, DDSURFACEDESC2 *, void *, void *);
  HRESULT (__stdcall *FlipToGDISurface)(void *);
  HRESULT (__stdcall *GetCaps)(void *, void *, void *);
  HRESULT (__stdcall *GetDisplayMode)(void *, DDSURFACEDESC2 *);
  HRESULT (__stdcall *GetFourCCCodes)(void *, DWORD *, DWORD *);
  HRESULT (__stdcall *GetGDISurface)(void *, CIDirectDrawSurface4 **);
  HRESULT (__stdcall *GetMonitorFrequency)(void *, DWORD *);
  HRESULT (__stdcall *GetScanLine)(void *, DWORD *);
  HRESULT (__stdcall *GetVerticalBlankStatus)(void *, int *);
  HRESULT (__stdcall *Initialize)(void *, void *);
  HRESULT (__stdcall *RestoreDisplayMode)(void *);
  HRESULT (__stdcall *SetCooperativeLevel)(void *, void *, DWORD);
  HRESULT (__stdcall *SetDisplayMode)(void *, DWORD, DWORD, DWORD, DWORD, DWORD);
  HRESULT (__stdcall *GetAvailableVidMem)(void *, DDSCAPS2 *, DWORD *, DWORD *);
  HRESULT (__stdcall *GetSurfaceFromDC)(void *, void *, CIDirectDrawSurface4 **);
  HRESULT (__stdcall *WaitForVerticalBlank)(void *);
  HRESULT (__stdcall *RestoreAllSurfaces)(void *);
  HRESULT (__stdcall *TestCooperativeLevel)(void *);
  HRESULT (__stdcall *GetDeviceIdentifier)(void *, void *, DWORD);
  HRESULT (__stdcall *StartModeTest)(void *, void *, DWORD, DWORD);
  HRESULT (__stdcall *EvaluateMode)(void *, DWORD, DWORD *);
} CCIDirectDraw4Vtbl;

typedef struct CCIDirectDrawSurface4Vtbl
{
  HRESULT (__stdcall *QueryInterface)(void *, const void *, void **);
  DWORD   (__stdcall *AddRef)(void *);
  DWORD   (__stdcall *Release)(void *);
  HRESULT (__stdcall *AddAttachedSurface)(void *, CIDirectDrawSurface4 *);
  HRESULT (__stdcall *AddOverlayDirtyRect)(void *, void *);
  HRESULT (__stdcall *Blt)(void *, void *, CIDirectDrawSurface4 *, void *, DWORD, void *);
  HRESULT (__stdcall *BltBatch)(void *, void *, DWORD, DWORD);
  HRESULT (__stdcall *BltFast)(void *, DWORD, DWORD, CIDirectDrawSurface4 *, void *, DWORD);
  HRESULT (__stdcall *DeleteAttachedSurface)(void *, DWORD, CIDirectDrawSurface4 *);
  HRESULT (__stdcall *EnumAttachedSurfaces)(void *, void *, void *);
  HRESULT (__stdcall *EnumOverlayZOrders)(void *, DWORD, void *, void *);
  HRESULT (__stdcall *Flip)(void *, CIDirectDrawSurface4 *, DWORD);
  HRESULT (__stdcall *GetAttachedSurface)(void *, DDSCAPS2 *, CIDirectDrawSurface4 **);
  HRESULT (__stdcall *GetBltStatus)(void *, DWORD);
  HRESULT (__stdcall *GetCaps)(void *, void *);
  HRESULT (__stdcall *GetClipper)(void *, CIDirectDrawClipper **);
  HRESULT (__stdcall *GetColorKey)(void *, DWORD, void *);
  HRESULT (__stdcall *GetDC)(void *, void *);
  HRESULT (__stdcall *GetFlipStatus)(void *, DWORD);
  HRESULT (__stdcall *GetOverlayPosition)(void *, LONG *, LONG *);
  HRESULT (__stdcall *GetPalette)(void *, IDirectDrawPalette **);
  HRESULT (__stdcall *GetPixelFormat)(void *, DDPIXELFORMAT *);
  HRESULT (__stdcall *GetSurfaceDesc)(void *, DDSURFACEDESC2 *);
  HRESULT (__stdcall *Initialize)(void *, void *, DDSURFACEDESC2 *);
  HRESULT (__stdcall *IsLost)(void *);
  HRESULT (__stdcall *Lock)(void *, void *, DDSURFACEDESC2 *, DWORD, void *);
  HRESULT (__stdcall *ReleaseDC)(void *, void *);
  HRESULT (__stdcall *Restore)(void *);
  HRESULT (__stdcall *SetClipper)(void *, CIDirectDrawClipper *);
  HRESULT (__stdcall *SetColorKey)(void *, DWORD, DDCOLORKEY *);
  HRESULT (__stdcall *SetOverlayPosition)(void *, LONG, LONG);
  HRESULT (__stdcall *SetPalette)(void *, IDirectDrawPalette *);
  HRESULT (__stdcall *Unlock)(void *, void *);
  HRESULT (__stdcall *UpdateOverlay)(void *, void *, CIDirectDrawSurface4 *, void *, DWORD, void *);
  HRESULT (__stdcall *UpdateOverlayDisplay)(void *, DWORD);
  HRESULT (__stdcall *UpdateOverlayZOrder)(void *, DWORD, CIDirectDrawSurface4 *);
  HRESULT (__stdcall *GetDDInterface)(void *, void **);
  HRESULT (__stdcall *PageLock)(void *, DWORD);
  HRESULT (__stdcall *PageUnlock)(void *, DWORD);
} CCIDirectDrawSurface4Vtbl;

typedef struct CCIDirectDrawClipperVtbl
{
  HRESULT (__stdcall *QueryInterface)(void *, const void *, void **);
  DWORD   (__stdcall *AddRef)(void *);
  DWORD   (__stdcall *Release)(void *);
  HRESULT (__stdcall *GetClipList)(void *, void *, void *, DWORD *);
  HRESULT (__stdcall *GetHWnd)(void *, void **);
  HRESULT (__stdcall *Initialize)(void *, void *, DWORD);
  HRESULT (__stdcall *IsClipListChanged)(void *, int *);
  HRESULT (__stdcall *SetClipList)(void *, void *, DWORD);
  HRESULT (__stdcall *SetHWnd)(void *, DWORD, void *);
} CCIDirectDrawClipperVtbl;

struct CIDirectDraw4 { CCIDirectDraw4Vtbl *lpVtbl; };
struct CIDirectDrawSurface4 { CCIDirectDrawSurface4Vtbl *lpVtbl; };
struct CIDirectDrawClipper { CCIDirectDrawClipperVtbl *lpVtbl; };

/* ---- DirectInput COM vtable wrappers ----------------------------------- */

typedef struct DIMOUSESTATE
{
  LONG lX;
  LONG lY;
  LONG lZ;
  BYTE rgbButtons[4];
} DIMOUSESTATE;

typedef struct IDirectInputDeviceVtbl
{
  HRESULT (__stdcall *QueryInterface)(void *, const void *, void **);
  DWORD   (__stdcall *AddRef)(void *);
  DWORD   (__stdcall *Release)(void *);
  HRESULT (__stdcall *GetCapabilities)(void *, void *);
  HRESULT (__stdcall *EnumObjects)(void *, void *, void *, DWORD);
  HRESULT (__stdcall *GetProperty)(void *, const void *, void *);
  HRESULT (__stdcall *SetProperty)(void *, const void *, const void *);
  HRESULT (__stdcall *Acquire)(void *);
  HRESULT (__stdcall *Unacquire)(void *);
  HRESULT (__stdcall *GetDeviceState)(void *, DWORD, void *);
  HRESULT (__stdcall *GetDeviceData)(void *, DWORD, void *, DWORD *, DWORD);
  HRESULT (__stdcall *SetDataFormat)(void *, const void *);
  HRESULT (__stdcall *SetEventNotification)(void *, void *);
  HRESULT (__stdcall *SetCooperativeLevel)(void *, void *, DWORD);
  HRESULT (__stdcall *GetObjectInfo)(void *, void *, DWORD, DWORD);
  HRESULT (__stdcall *GetDeviceInfo)(void *, void *);
  HRESULT (__stdcall *RunControlPanel)(void *, void *, DWORD);
  HRESULT (__stdcall *Initialize)(void *, void *, DWORD, const void *);
} IDirectInputDeviceVtbl;

struct IDirectInputDevice { IDirectInputDeviceVtbl *lpVtbl; };

typedef struct DIOBJECTDATAFORMAT
{
  const GUID *pguid;
  DWORD dwOfs;
  DWORD dwType;
  DWORD dwFlags;
} DIOBJECTDATAFORMAT;

typedef struct DIDATAFORMAT
{
  DWORD dwSize, dwObjSize, dwFlags, dwDataSize, dwNumObjs;
  DIOBJECTDATAFORMAT *rgodf;
} DIDATAFORMAT;

typedef struct DIPROPHEADER { DWORD dwSize, dwHeaderSize, dwObj, dwHow; } DIPROPHEADER;
typedef struct DIPROPDWORD { DIPROPHEADER diph; DWORD dwData; } DIPROPDWORD;
typedef struct DIMOUSESTATE2 { LONG lX, lY, lZ; BYTE rgbButtons[8]; } DIMOUSESTATE2;

struct IDirectInputA;
struct IDirectInputDeviceA;

typedef struct IDirectInputDeviceAVtbl
{
  HRESULT (__stdcall *QueryInterface)(void *, const GUID &, void **);
  DWORD   (__stdcall *AddRef)(void *);
  DWORD   (__stdcall *Release)(void *);
  HRESULT (__stdcall *GetCapabilities)(void *, void *);
  HRESULT (__stdcall *EnumObjects)(void *, void *, void *, DWORD);
  HRESULT (__stdcall *GetProperty)(void *, const GUID &, void *);
  HRESULT (__stdcall *SetProperty)(void *, DWORD, const DIPROPHEADER *);
  HRESULT (__stdcall *Acquire)(void *);
  HRESULT (__stdcall *Unacquire)(void *);
  HRESULT (__stdcall *GetDeviceState)(void *, DWORD, void *);
  HRESULT (__stdcall *GetDeviceData)(void *, DWORD, void *, DWORD *, DWORD);
  HRESULT (__stdcall *SetDataFormat)(void *, const DIDATAFORMAT *);
  HRESULT (__stdcall *SetEventNotification)(void *, HANDLE);
  HRESULT (__stdcall *SetCooperativeLevel)(void *, HWND, DWORD);
} IDirectInputDeviceAVtbl;

struct IDirectInputDeviceA { IDirectInputDeviceAVtbl *lpVtbl; };

typedef struct IDirectInputAVtbl
{
  HRESULT (__stdcall *QueryInterface)(void *, const GUID &, void **);
  DWORD   (__stdcall *AddRef)(void *);
  DWORD   (__stdcall *Release)(void *);
  HRESULT (__stdcall *CreateDevice)(void *, const GUID &, IDirectInputDeviceA **, void *);
  HRESULT (__stdcall *EnumDevices)(void *, DWORD, void *, void *, DWORD);
  HRESULT (__stdcall *GetDeviceStatus)(void *, const GUID &);
  HRESULT (__stdcall *RunControlPanel)(void *, HWND, DWORD);
  HRESULT (__stdcall *Initialize)(void *, HINSTANCE, DWORD);
} IDirectInputAVtbl;

struct IDirectInputA { IDirectInputAVtbl *lpVtbl; };

enum { DIPROP_DWORD = 2 };

extern "C" const GUID GUID_SysMouse;
extern "C" const GUID GUID_SysKeyboard;
extern "C" const GUID GUID_XAxis;
extern "C" const GUID GUID_YAxis;
extern "C" const GUID GUID_ZAxis;
extern "C" const DIDATAFORMAT c_dfDIMouse;
extern "C" const DIDATAFORMAT c_dfDIKeyboard;

extern "C" HRESULT __stdcall DirectInputCreateA(HINSTANCE hinst, DWORD dwVersion,
                                                IDirectInputA **ppDI, void *punkOuter);

#endif /* CI_DIRECTX_H */
