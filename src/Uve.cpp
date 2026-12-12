/* Uve.cpp - Unified UVE engine translation unit (shipped 0x40F5FC..0x41748F) */
#include <windows.h>
#include <ddraw.h>
#include <mmreg.h>
#include <dsound.h>
#include <vcl.h>
#include <stdlib.h>
#include <string.h>

#include "Uve.h"



/* Global QPTimer (BSS 0x45C1D8, 12 B) */
#pragma option push -k-
QPTimer g_timer;
#pragma option pop


/* ==== qptimer.cpp ==== */
/* 0x40F608 — this is NOT a plain "Timer_Init" function: it is the
 * QPTimer constructor (EH prologue + "return this", no vtable).  Byte-exact
 * against the original with the ctor shape below.
 *
 * QPTimer: +0 double secPerTick, +8 bool valid.
 */


QPTimer::QPTimer()
{
  LARGE_INTEGER freq;
  valid = 0;
  QueryPerformanceFrequency(&freq);
  if (freq.QuadPart)
  {
    secPerTick = 1.0f / (double)freq.QuadPart;
    valid = 1;
  }
}
#pragma option push -k

/* ==== timer_impl.cpp ==== */
#pragma option -k



extern "C" QPTimer *Timer_Init(QPTimer *timer);
QPTimer *Timer_Init(QPTimer *timer)
{
  timer->valid = 0;
  LARGE_INTEGER freq;
  QueryPerformanceFrequency(&freq);
  if (freq.QuadPart)
  {
    timer->secPerTick = 1.0 / (double)freq.QuadPart;
    timer->valid = 1;
  }
  return timer;
}

extern "C" int Timer_NowMs(QPTimer *timer);
int Timer_NowMs(QPTimer *timer)
{
  if (timer->valid)
  {
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (int)(counter.QuadPart * timer->secPerTick * 1000.0);
  }
  else
  {
    return Timer_NowMs(timer);
  }
}

/* ==== timer_slot.cpp ==== */
#pragma option -k
extern "C" int Timer_NowGlobal(int *timer);   /* apidecl.h */
extern "C" int Timer_SlotInit(int *slot, int value);
int Timer_SlotInit(int *slot, int value)
{
  *slot = Timer_NowGlobal(slot);
  return slot[1] = value;
}

/* ==== timer_nowglobal.cpp ==== */
#pragma option -k

extern "C" int Timer_NowMs(QPTimer *timer);
extern QPTimer g_timer;
/* 0x40F6B8: push g_timer; call Timer_NowMs; ret.  The caller-supplied argument is
 * pushed but never read, so the parameter stays in the signature. */
extern "C" int Timer_NowGlobal(int *timer);
int Timer_NowGlobal(int *timer) { (void)timer; return (int)Timer_NowMs(&g_timer); }

/* ==== timer_frame.cpp ==== */
#pragma option -k
extern "C" int Timer_NowGlobal(int *timer);   /* apidecl.h */
/* Sleep is KERNEL32's import, not ours.  There used to be an empty local
 * definition here, which made ILINK32 drop the import entirely (no reference
 * to the thunk -> no .idata entry); the original image imports it. */
extern "C" void __stdcall Sleep(unsigned long ms);
extern "C" int FrameLimiter_Wait(int *limiter);
int FrameLimiter_Wait(int *limiter)
{
  int waitMs = *limiter + limiter[1] - Timer_NowGlobal(limiter);
  if (waitMs > 0) Sleep(waitMs);
  return *limiter = Timer_NowGlobal(limiter);
}

/* ==== timer_elapsed.cpp ==== */
#pragma option -k
extern "C" int Timer_NowGlobal(int *timer);   /* apidecl.h */
extern "C" int Timer_Elapsed(int *timer);
int Timer_Elapsed(int *timer) { return Timer_NowGlobal(timer) - *timer; }
#pragma option pop


/* ==== entitylist_update.cpp ==== */


/* MERGE-LANE round 2 (record kill): EntityNode is a FLAT view now - its
 * @EntityNode@3 record + vtable + the two dead out-of-line bodies
 * (~EntityNode/EntityNode::Update) were ours-only.  The virtual Update call
 * goes through Sprite's slot 1 (same [vptr+4] dispatch; UveListOwner's shipped
 * VMT 0x450644 is [dtor, Update]); the delete casts to UveBase (surviving
 * polymorphic type, identical deleting-dtor sequence). */
struct EntityNode
{
  void *vmt;                    /* +0x00 */
  char pad0[4];                 /* +0x04 */
  EntityNode *next;             /* +0x08 */
  char pad1[4];                 /* +0x0C */
  unsigned char dead;          /* +0x10 */
  char pad2[0x9C - 0x11];
};



extern "C" void EntityList_Update(void *host);
void UveListOwner::Update()
{
#define host this
  ListIter it(&host->anchor);
  while (it)
  {
    EntityNode *cur = (EntityNode *)*it;
    ++it;
    ((Sprite *)cur)->Update();
    if (cur->dead)
    {
      ((dlist<UveBase> *)&host->anchor)->remove((UveBase *)cur);
      delete (UveBase *)cur;
    }
  }
#undef host
}

/* R9: EntityList_Update C wrapper deleted - all 3 callers respelled to the
 * qualified non-virtual member call (shipped sites are push-this direct calls). */


/* ==== surfclass.cpp ==== */
/* ROUND 5 (merge lane): this file used to declare its own `class Surf` - a
 * second, identical-layout copy of viewdecl.h's `Surface`.  The shipped has
 * ONE class (its RTTI: "Surface"), with the (dx) ctor row at 0x40F798 and the
 * (dx,file) ctor row at 0x40F84C both chaining the same vptrs.  Surf here was
 * the (dx) overload under a wrong name: our link emitted BOTH @Surf@3 and
 * @Surface@3 records where the shipped emits one.  The class declaration now
 * comes from viewdecl.h; only the two out-of-line definitions live here. */
__cdecl Surface::Surface(void *dx) : UveBase(dx)
{
  self = this;
  w = h = 0;
  hotX = hotY = 0;
  f40 = 1;
  scale = 1.0;
  ddsurf = 0;
  clipper = 0;
  flags = 0x8000;
}
void __uve_dead_arial() { (void)"Arial"; }

/* ==== surface_loadfile.cpp ==== */
/* Surface::Surface  (Surface_LoadFile) @0x40F84C - 1054 B - instruction-exact.
 *
 * A __cdecl ctor: `this` at [ebp+8], `dx` at [ebp+0xc], the by-value
 * `AnsiString file` at [ebp+0x10] (destroyed in the epilogue).  The body has
 * no SetColorKey-on-load; the last call is IDirectDrawSurface4::SetColorKey
 * with DDCKEY_SRCBLT (8).
 *
 * FIVE facts decide the match (each one is a separate instruction level):
 *
 *  1. NOT ONE `this` reference more than the binary has.  BCC32 spends esi on
 *     the *address* of the `this` slot (`lea esi,[ebp+8]` at instruction 6,
 *     then `mov ecx,[esi]` for all ~30 member contacts) as soon as the function
 *     contains a reference or two too many; the binary re-reads `[ebp+8]`
 *     directly at every use.  Measured: our model had 31 `[esi]`/`[ebp+8]`
 *     reloads against the binary's 29, and the two extra ones were the
 *     `BitBlt(..., w, h, ...)` operands - the binary passes the DESCRIPTOR
 *     fields there (`desc.dwWidth` / `desc.dwHeight`, i.e. [ebp-0xd4] /
 *     [ebp-0xd8], loaded straight off the stack).  With `w, h` the row
 *     collapses: 337/329, frame 4 bytes too big, memDC spilled to [ebp-0x5c],
 *     `st` pushed from esi to edi, and three branch displacements off.  With
 *     the descriptor operands BCC gives up the based-address form, the
 *     prologue becomes byte-exact (mov eax,<EHtbl>; push ebx; push esi;
 *     push edi) and esi is free for `st`, edi for `memDC`.
 *     (Note `self = this` on its own is NOT the trigger - it produces the two
 *     `mov reg,[ebp+8]` the binary has, once the reload count is back to 29.)
 *  2. `HRESULT hr`, `HDC memDC` and `ColorKey ck` are declared UNINITIALISED at
 *     the top and assigned later: `HRESULT hr = <call>` adds an EH
 *     region-close (`mov WORD [ebp-0x48],0x14`) before each `if (hr)`
 *     (playbook 13a/12d).
 *  3. the declaration ORDER of the three is `memDC, ck, hr` - BCC32 hands the
 *     slots out in reverse declaration order, so this is what puts surfDC at
 *     [ebp-0x64] and ck at [ebp-0x60]/[ebp-0x5c].  `surfDC` itself is declared
 *     inline, right before the GetDC call.
 *  4. the color key is a CHAINED zero, written `ck.hi = ck.lo = 0;`: one
 *     `xor eax,eax` shared by both stores, low dword first (chained assignment
 *     is right-to-left, playbook 77).  `ck.lo = 0; ck.hi = 0;` costs a second
 *     `xor`.
 *  5. `{ if (st) delete st; }` - the braces around the *if* (not around the
 *     delete) are what make the `je` land on the region-close store at
 *     [ebp-0x48] like the binary does.  Same lever as Surface::LoadBMP.
 *
 * Symbols (see stubs.cpp): Log_Write, UveFileManager_AddFile, UveDX_Error,
 * Surface_setAnchor.
 */


#define szDESC 0x7c
typedef struct { int dwSize, dwFlags, dwHeight, dwWidth, lPitch, dwBackBufferCount,
  dwMipMapCount, dwAlphaBitDepth, dwReserved, lpSurface, ddck[8], ddpf[8], capsCaps,
  caps2[3], dwTextureStage; } SurfDesc;
typedef struct { int lo, hi; } ColorKey;

/* Log_Write via UveDX::log macro in apidecl.h */
struct UveFileManager;


Surface::Surface(void *dx, AnsiString file) : UveBase(dx)
{
  HDC memDC;
  ColorKey ck;
  HRESULT hr;
  Graphics::TBitmap *bmp = new Graphics::TBitmap;
  self = this;
  f40 = 1;
  scale = 1.0;
  clipper = 0;
  flags = 0x8000;
  Log_Write(owner, "Loading file [" + file + "].");
  TFileStream *st = (TFileStream *)UveFileManager_AddFile(((UveDX *)owner)->fileMgr, file, 0);
  bmp->LoadFromStream(st);
  { if (st) delete st; }   /* R22 emitter recast: kills band TStream-dtor emission (R18b/R20 lever, +0 linked cost) */
  w = bmp->Width;
  h = bmp->Height;
  setAnchor(5);
  SurfDesc desc;
  memset(&desc, 0, szDESC);
  desc.dwSize = szDESC;
  desc.dwFlags = 7;
  desc.capsCaps = 0x40;
  desc.dwWidth = w;
  desc.dwHeight = h;
  hr = ((HRESULT (__stdcall *)(void *, void *, void **, void *))(*(void ***)((UveDX *)owner)->device)[6])(((UveDX *)owner)->device, &desc, &ddsurf, 0);
  if (hr) UveDX_FatalError(owner, "Surface::Surface()", "Cannot create surface", (int)hr);
  memDC = CreateCompatibleDC(0);
  if (!memDC) UveDX_FatalError(owner, "Surface::Surface()", "Cannot create compatible DC", -1);
  SelectObject(memDC, bmp->Handle);
  HDC surfDC;
  hr = ((HRESULT (__stdcall *)(void *, HDC *))(*(void ***)(void *)ddsurf)[68 / 4])(ddsurf, &surfDC);
  if (hr) UveDX_FatalError(owner, "Surface::Surface()", "Cannot get device context", (int)hr);
  BitBlt(surfDC, 0, 0, desc.dwWidth, desc.dwHeight, memDC, 0, 0, SRCCOPY);
  ((HRESULT (__stdcall *)(void *, HDC))(*(void ***)(void *)ddsurf)[104 / 4])(ddsurf, surfDC);
  DeleteDC(memDC);
  ck.hi = ck.lo = 0;
  ((HRESULT (__stdcall *)(void *, int, ColorKey *))(*(void ***)(void *)ddsurf)[116 / 4])(ddsurf, 8, &ck);
  delete bmp;
}

/* ROUND 5 (merge lane): the empty `Surface::~Surface() {}` definition was
 * DELETED.  With the Surf/Surface split merged (viewdecl.h's one class),
 * there is exactly one dtor definition - surfclass.cpp's real 111-B row body
 * (@0x40FC94, the clipper/ddsurf releases), which the merged class's vtable
 * slot-0 references.  The empty definition would have been a second COMDEF
 * for the same mangled name and, being earlier in link order
 * (unit_game1x before unit_tlist3), it would have won the race and stolen
 * the gated row - the exact players.cpp/Player_TakeHit trap. */

#undef szDESC

/* ==== surface_createblank.cpp ==== */
/* Surface::Surface(void *dx, int w, int h) - the blank-surface construction
 * path the shipped image names but whose code ILINK32 dropped.
 *
 * Evidence (shipped .data pool 0x450b80ff - the Surface/file-manager unit,
 * directly after the from-file ctor's three error literals and before the
 * Surface::LoadBMP literals, i.e. this body sat between the two in source
 * order):
 *
 *   "Creating blank Surface ["  "x"  "]."
 *   "Surface::Surface()"  "Cannot create surface"
 *
 * - one log line "Creating blank Surface [" + <w> + "x" + <h> + "]." -
 *   the same fragmented-literal shape the from-file ctor's
 *   "Loading file [" + file + "]." line has;
 * - then a fourth "Surface::Surface()" diagnostic copy with the same
 *   "Cannot create surface" text the from-file path uses for its
 *   CreateSurface failure (the shipped pool carries four copies of
 *   "Surface::Surface()", ours had three).
 *
 * No imm32 in the shipped image references these strings: the overload was
 * never called, so ILINK32 dropped it; only the pooled literals survived.
 * Kept dead here, exactly like the shipped link left it (no manifest row).
 *
 * The create sequence mirrors the from-file ctor's (surface_loadfile.cpp):
 * same SurfDesc, same caps 0x40, same CreateSurface call shape.
 */

#define szDESC 0x7c
/* SurfDesc under a local name: surface_loadfile.cpp declares the same POD view
 * earlier in this merged unit. */
typedef struct { int dwSize, dwFlags, dwHeight, dwWidth, lPitch, dwBackBufferCount,
  dwMipMapCount, dwAlphaBitDepth, dwReserved, lpSurface, ddck[8], ddpf[8], capsCaps,
  caps2[3], dwTextureStage; } SurfDescBlank;

/* Log_Write via UveDX::log macro */

__cdecl Surface::Surface(void *dx, int cw, int ch) : UveBase(dx)
{
  HRESULT hr;
  self = this;
  f40 = 1;
  scale = 1.0;
  clipper = 0;
  flags = 0x8000;
  w = cw;
  h = ch;
  hotX = 0;
  hotY = 0;
  Log_Write(owner, "Creating blank Surface [" + IntToStr(cw) + "x" + IntToStr(ch) + "].");
  SurfDescBlank desc;
  memset(&desc, 0, szDESC);
  desc.dwSize = szDESC;
  desc.dwFlags = 7;
  desc.capsCaps = 0x40;
  desc.dwWidth = w;
  desc.dwHeight = h;
  hr = ((HRESULT (__stdcall *)(void *, void *, void **, void *))(*(void ***)((UveDX *)owner)->device)[6])(((UveDX *)owner)->device, &desc, &ddsurf, 0);
  if (hr) UveDX_FatalError(owner, "Surface::Surface()", "Cannot create surface", (int)hr);
  setAnchor(5);
}

#undef szDESC

/* ==== surface_dtor.cpp ==== */
Surface::~Surface()
{
  if (clipper)
    ((void (__stdcall *)(void *))(*(void ***)clipper)[2])(clipper);
  if (ddsurf)
    ((void (__stdcall *)(void *))(*(void ***)ddsurf)[2])(ddsurf);
}

/* ==== surface_loadbmp.cpp ==== */
/* Surface::LoadBMP @0x40FD04 - 722 B, 235 instructions - instruction-exact.
 *
 * A __cdecl MEMBER of Surface (`this` in ebx before __InitExceptBlockLDTC;
 * note it is `mov ebx,[ebp+8]`, NOT the `lea esi,[ebp+8]` based-address form
 * that the ctor at 0x40F84C needs to avoid).  Parameter 2 is a by-value
 * AnsiString, x/y are ints, the return type is void, and there is no
 * SetColorKey at the end.  Decoded from the byte stream:
 *   - `new Graphics::TBitmap` first, then the log chain
 *     Log_Write(owner, "Loading BMP onto surface [" + file + "].")
 *     (0x44C2B4 cstr+AnsiString, 0x44BFD0 AnsiString(cstr), 0x44C158
 *      AnsiString+AnsiString; Log_Write @0x40B1E0 takes the data pointer);
 *   - UveFileManager_AddFile(owner->files(+0x38), file, 0) into the bitmap
 *     through vtable slot 0x50 (LoadFromStream);
 *   - CreateCompatibleDC(0) with the "Cannot create compatible DC" error,
 *     SelectObject(memDC, bmp->Handle) (slot 0x60), GetDC (slot 17) with
 *     "Cannot get device context", the -32768 centring against `w`/`h`
 *     with bmp->Width (0x2C) / bmp->Height (0x20), BitBlt SRCCOPY,
 *     ReleaseDC (slot 26), DeleteDC and `delete bmp`.
 *
 * THE ONE THING THAT DECIDES THIS ROW: the braces go around the whole `if`,
 *
 *     { if (st) delete st; }
 *
 * and not around the delete.  With `if (st) { delete st; }` the body is
 * instruction-identical but the FIRST `je` of the delete expansion points one
 * instruction too far (0x121 instead of 0x11b), i.e. the EH region-close store
 * `mov WORD [ebp-0x40],0x8` ends up inside the then-path instead of at the
 * join - the exact trap recorded in playbook 74a.  A bare `if (st) delete st;`
 * loses that store altogether (234 instructions), and a bare `delete st;`
 * drops the `test reg,reg` guard (234).  Same lever as Surface::Surface.
 */

/* Log_Write via UveDX::log macro in apidecl.h */
struct UveFileManager;
void __cdecl Surface::LoadBMP(AnsiString file, int x, int y)
{
  HDC memDC;
  HDC surfDC;
  HRESULT hr;
  Graphics::TBitmap *bmp = new Graphics::TBitmap;
  Log_Write(owner, "Loading BMP onto surface [" + file + "].");
  TFileStream *st = (TFileStream *)UveFileManager_AddFile(((UveDX *)owner)->fileMgr, file, 0);
  bmp->LoadFromStream(st);
  { if (st) delete st; }   /* R22 emitter recast: kills band TStream-dtor emission (R18b/R20 lever, +0 linked cost) */
  memDC = CreateCompatibleDC(0);
  if (!memDC)
    UveDX_FatalError(owner, "Surface::loadBMP()", "Cannot create compatible DC", -1);
  SelectObject(memDC, bmp->Handle);
  hr = ((HRESULT (__stdcall *)(void *, HDC *))(*(void ***)ddsurf)[68 / 4])(ddsurf, &surfDC);
  if (hr)
    UveDX_FatalError(owner, "Surface::loadBMP()", "Cannot get device context", (int)hr);
  if (x == -32768) x = (w - bmp->Width) / 2;
  if (y == -32768) y = (h - bmp->Height) / 2;
  BitBlt(surfDC, x, y, bmp->Width, bmp->Height, memDC, 0, 0, SRCCOPY);
  ((HRESULT (__stdcall *)(void *, HDC))(*(void ***)ddsurf)[104 / 4])(ddsurf, surfDC);
  DeleteDC(memDC);
  delete bmp;
}
#define IDirectDraw4 CIDirectDraw4
#define IDirectDrawSurface4 CIDirectDrawSurface4
#define IDirectDrawClipper CIDirectDrawClipper


/* ==== surface_createprimary.cpp ==== */

/* 0x40FFD8 Surface_CreatePrimary - 441 B, instruction-exact.
 *
 * Companion of Surface_CreateBack. Builds a DDSURFACEDESC2 for the primary
 * surface: fullscreen requests DDSCAPS_PRIMARYSURFACE|FLIP|COMPLEX with one
 * back buffer (dwFlags 0x21, caps 0x218), windowed only DDSCAPS_PRIMARYSURFACE
 * (dwFlags 1, caps 0x200). On windowed it also creates the clipper and attaches
 * it to the surface. The window handle goes through a __fastcall helper — the
 * binary calls it with the handle in eax and no stack argument.
 */
/* VCL: @TWinControl@GetHandle$qqrv via <vcl.h> */

void Surface::createPrimary()
{
  w = ((UveDX *)owner)->width;   /* R14a: pod owner (UveDX*) == viewdecl owner +0x0C cast */
  h = ((UveDX *)owner)->height;
  DDSURFACEDESC2 desc;
  memset(&desc, 0, sizeof(desc));
  desc.dwSize = sizeof(desc);
  if (((UveDX *)owner)->fullscreen)   /* R14a: pod f5c == viewdecl fullscreen +0x5C */
  {
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    desc.dwBackBufferCount = 1;
  }
  else
  {
    desc.dwFlags = DDSD_CAPS;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
  }
  HRESULT hr = ((IDirectDraw4 *)((UveDX *)owner)->device)->lpVtbl->CreateSurface(((UveDX *)owner)->device, &desc, (IDirectDrawSurface4 **)&ddsurf, 0);   /* R14a: surf==ddsurf +0x38 */
  if (hr)
    UveDX_FatalError(owner, "Surface::createAsFront()", "Cannot create front surface(s)", hr);
  if (!((UveDX *)owner)->fullscreen)
  {
    hr = ((IDirectDraw4 *)((UveDX *)owner)->device)->lpVtbl->CreateClipper(((UveDX *)owner)->device, 0, (IDirectDrawClipper **)&clipper, 0);   /* R14a: clip==clipper +0x3C */
    if (hr)
      UveDX_FatalError(owner, "Surface::createAsFront()", "Cannot create front clipper", hr);
    void *h = (void *)((TWinControl *)((UveDX *)owner)->form)->Handle;   /* R14a: pod hwnd == viewdecl form +0x1C */
    ((IDirectDrawClipper *)clipper)->lpVtbl->SetHWnd(clipper, 0, h);
    ((IDirectDrawSurface4 *)ddsurf)->lpVtbl->SetClipper(ddsurf, (IDirectDrawClipper *)clipper);
  }
  flags = 0;   /* R14a: pod f34 == viewdecl flags +0x34 */
  Surface_SetColorKey(this, 0, 0);
}

/* ==== surface_createback.cpp ==== */
/* 0x410194 Surface_CreateBack - 337 B, instruction-exact.
 *
 * Built against the self-contained DirectDraw 7 subset in ddraw_min.h: the
 * DDSURFACEDESC2/DDSCAPS2 layouts and the IDirectDraw4 / IDirectDrawSurface4
 * vtable slot order are byte-identical to the DX7 SDK, so no SDK install is
 * needed to reproduce this function.
 *
 * The trailing sequence matters: AttachBackClipper(s); s->f34 = 0; then the
 * three-argument SetSomething(s, 0, 0) — in that order.
 */

void Surface::createBack()
{
  w = ((UveDX *)owner)->width;   /* R14a: owner cast (see createprimary) */
  h = ((UveDX *)owner)->height;
  DDSURFACEDESC2 desc;
  memset(&desc, 0, sizeof(desc));
  desc.dwSize = sizeof(desc);
  HRESULT hr;
  if (((UveDX *)owner)->fullscreen)   /* R14a: pod f5c == fullscreen */
  {
    DDSCAPS2 caps;
    memset(&caps, 0, sizeof(caps));
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    hr = ((IDirectDrawSurface4 *)((Surface *)((UveDX *)owner)->surf24)->ddsurf)->lpVtbl->GetAttachedSurface(((Surface *)((UveDX *)owner)->surf24)->ddsurf, &caps, (IDirectDrawSurface4 **)&ddsurf);   /* R14a: pod backbuf@+0x24 == surf24 (primary) */
  }
  else
  {
    desc.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH;
    desc.dwWidth = ((Surface *)((UveDX *)owner)->surf24)->w;
    desc.dwHeight = ((Surface *)((UveDX *)owner)->surf24)->h;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
    hr = ((IDirectDraw4 *)((UveDX *)owner)->device)->lpVtbl->CreateSurface(((UveDX *)owner)->device, &desc, (IDirectDrawSurface4 **)&ddsurf, 0);   /* R14a: surf==ddsurf */
  }
  if (hr)
    UveDX_FatalError(owner, "Surface::createAsBack()", "Cannot create back surface", hr);
  Surface_AttachBackClipper(this);
  flags = 0;   /* R14a: f34==flags */
  Surface_SetColorKey(this, 0, 0);
}

/* ==== surface_attachbackclipper.cpp ==== */
/* 0x4102E8 Surface_AttachBackClipper - 176 B, instruction-exact.
 *
 * Creates the DirectDraw clipper for the back buffer and attaches it to the
 * surface. The intermediate call is `((Surface *)s)->attachClipper( NULL)` - the
 * same two-argument (surf, rect) shape as `Surface_setAnchor(s, 0)`, which is
 * why EQUAL(code) hid it: the mask blanks the rel32.
 */
extern "C" void Surface_AttachBackClipper(Surface *s);
void Surface_AttachBackClipper(Surface *s)
{
  HRESULT hr = ((IDirectDraw4 *)((UveDX *)s->owner)->device)->lpVtbl->CreateClipper(((UveDX *)s->owner)->device, 0, (IDirectDrawClipper **)&s->clipper, 0);   /* R14a: clip==clipper */
  if (hr)
    UveDX_FatalError(s->owner, "UveDX::UveDX()", "Cannot create back clipper", hr);
  ((Surface *)s)->attachClipper( 0);
  ((IDirectDrawSurface4 *)s->ddsurf)->lpVtbl->SetClipper(s->ddsurf, (IDirectDrawClipper *)s->clipper);   /* R14a: surf==ddsurf */
}
#undef IDirectDraw4
#undef IDirectDrawSurface4
#undef IDirectDrawClipper


/* ==== surface_attachclipper.cpp ==== */
struct IClipher
{
  virtual int q0(); virtual int q1(); virtual int q2(); virtual int q3();
  virtual int q4(); virtual int q5(); virtual int q6();
  virtual int __stdcall SetClipList(void *list, int flags);
};

/* a method: the shipped body reads the surface at [ebp+8] (`this`), then the
 * optional rect.  Same bytes, no self parameter (UNIT_LAYOUT Update 38). */
int Surface::attachClipper(void *rect_)
{
  RECT *rect = (RECT *)rect_;
  RECT def = {0, 0, w, h};
  RECT *r = rect ? rect : &def;
  struct RGNDATAHEADERX { int dwSize, iType, nCount, nRgnSize; RECT rcBound; };
struct RGNDATAX { RGNDATAHEADERX rdh; char Buffer[sizeof(RECT)]; };
  RGNDATAX rgn;
  rgn.rdh.dwSize = 0x20;
  rgn.rdh.iType = 1;
  rgn.rdh.nCount = 1;
  rgn.rdh.nRgnSize = 0;
  rgn.rdh.rcBound = *r;
  *(RECT *)rgn.Buffer = *r;
  return ((IClipher *)clipper)->SetClipList(&rgn, 0);
}
#define IDirectDraw4 CIDirectDraw4
#define IDirectDrawSurface4 CIDirectDrawSurface4
#define IDirectDrawClipper CIDirectDrawClipper


/* ==== surface_probecolor.cpp ==== */
/* Surface_ProbeColorKey @0x410410 — 221 B, 93 instructions, instruction-exact.
 *
 * Recovered with the DirectX 7 SDK headers (see DX_SDK.md): the pixel probe is
 * GDI (GetPixel/SetPixel) on the surface DC, then a Lock/Unlock round trip to
 * read back what the hardware actually stored. That value, masked to the
 * surface's colour depth, is the colour key the surface uses.
 *
 * Three shape details were what kept this from matching:
 *
 *  1. the wait loop must be `while ((hr = Lock(...)) == DDERR_WASSTILLDRAWING) ;`
 *     — the comparison uses the *call result* in eax while hr is copied to esi
 *     (`mov esi,eax` / `cmp eax,...`). A do/while compares esi and costs a byte.
 *  2. `unsigned bpp` (not int): the binary compares with `jae`, i.e. unsigned.
 *  3. `old` must be declared before `dc` so the stack slots land at [ebp-0x4]
 *     (old) and [ebp-0x8] (dc), and `key` must be the first local so it takes
 *     edi (`or edi,-1` ... `mov eax,edi`).
 *
 * Register file as recovered: ebx = this, esi = hr, edi = key,
 * [ebp-0x4] = old, [ebp-0x8] = dc, [ebp-0x84] = DDSURFACEDESC2 (dwSize 0x7c).
 *
 * Requires the DX7 SDK headers on the include path (build.sh adds $DX7SDK).
 */
#ifndef DDERR_WASSTILLDRAWING
#define DDERR_WASSTILLDRAWING 0x8876021CL   /* R22: DX7 MAKE_DDHRESULT(540), absent from ddraw_min.h */
#endif
#ifndef DD_OK
#define DD_OK 0L
#endif

struct UveDX;

/* A Surface method: it reads the surface's owner/depth/DD surface and returns the
 * key, i.e. `this` is the surface (the recovered register file already had
 * ebx = this), so no `self` parameter. */

int Surface::probeColorKey(int color)
{
  HRESULT hr;
  unsigned long key = -1;
  unsigned long old;
  HDC dc;

  if (((HRESULT (__stdcall *)(void *, HDC *))(*(void ***)ddsurf)[68 / 4])(ddsurf, &dc) == DD_OK)   /* R22: manual slot-17 GetDC (loadfile form) */
  {
    old = GetPixel(dc, 0, 0);
    SetPixel(dc, 0, 0, color);
    ((HRESULT (__stdcall *)(void *, HDC))(*(void ***)ddsurf)[104 / 4])(ddsurf, dc);   /* R22: manual slot-26 ReleaseDC */
  }

  DDSURFACEDESC2 ddsd;
  ddsd.dwSize = sizeof(ddsd);
  while ((hr = ((HRESULT (__stdcall *)(void *, void *, void *, long, void *))(*(void ***)ddsurf)[100 / 4])(ddsurf, 0, &ddsd, 0, 0)) == DDERR_WASSTILLDRAWING)   /* R22: manual slot-25 Lock */
    ;

  if (hr == DD_OK)
  {
    key = *(unsigned long *)ddsd.lpSurface;
    unsigned bpp = ddsd.ddpfPixelFormat.dwRGBBitCount;
    if (bpp < 32) key &= (1 << bpp) - 1;
    ((HRESULT (__stdcall *)(void *, void *))(*(void ***)ddsurf)[128 / 4])(ddsurf, 0);   /* R22: manual slot-32 Unlock */
  }

  if (((HRESULT (__stdcall *)(void *, HDC *))(*(void ***)ddsurf)[68 / 4])(ddsurf, &dc) == DD_OK)   /* R22: manual slot-17 GetDC (loadfile form) */
  {
    SetPixel(dc, 0, 0, old);
    ((HRESULT (__stdcall *)(void *, HDC))(*(void ***)ddsurf)[104 / 4])(ddsurf, dc);   /* R22: manual slot-26 ReleaseDC */
  }
  return key;
}

/* ==== surface_setcolorkey.cpp ==== */
/* Surface: surfdecl.h (viewdecl.h), ddsurf +0x38 */

struct DDBLTFX_Min
{
  int dwSize;
  char pad[0x50 - 4];
  int low;
  int high;
  char tail[100 - 0x58];
};


extern "C" int Surface_SetColorKey(Surface *surf, void *rect, int key);
int Surface_SetColorKey(Surface *surf, void *rect, int key)
{
  Surface *s = surf;
  DDBLTFX_Min fx;
  memset(&fx, 0, 100);
  fx.dwSize = 100;
  fx.low = key;
  return ((IDirectDrawSurface4 *)s->ddsurf)->lpVtbl->Blt(s->ddsurf, rect, 0, 0, 0x1000400, &fx);
}
#undef IDirectDraw4
#undef IDirectDrawSurface4
#undef IDirectDrawClipper


/* ==== surface_fill.cpp ==== */
extern "C" int Surface_SetColorKey(Surface *, void *rect, int key);   /* R22: was apidecl.h (its void* AttachBackClipper decl: Only one of a set of overloaded functions can be "C" in band TU - S1 proven) */

/* a method: `this` takes the place of surf (UNIT_LAYOUT Update 38). */
int Surface::fillKeyed(void *rect, unsigned color)
{
  int key = ((Surface *)((UveDX *)owner)->surf24)->probeColorKey(color);
  return Surface_SetColorKey(this, rect, key);
}


/* ==== spriteblt.cpp ==== */
/* SpriteBlt @0x410564 — 218 B, 83 instructions, instruction-exact.
 *
 * The sprite blit primitive every entity draw goes through. Recovered with the
 * DX7 headers (DX_SDK.md) and written to match the binary exactly:
 *
 *   int SpriteBlt(Surface *spr, Surface *target, int x, int y,
 *                 RECT *psr, DDBLTFX *fx, double scale)
 *
 *  - parameter 1 is the *sprite*: its w/h/hotX/hotY/flags are used, and its
 *    ddsurf is the blit *source*; parameter 2 is the *target*, whose ddsurf is
 *    the blit destination (`((LPDIRECTDRAWSURFACE4)target->ddsurf)->Blt(&dr, ((LPDIRECTDRAWSURFACE4)spr->ddsurf), psr, ...)`);
 *  - a NULL source rect means the whole sprite: the local rect is filled from
 *    spr->w/spr->h (note the two zero stores come out top-then-left);
 *  - `scale == 1.0f` takes the integer path; otherwise the sum is done in x87
 *    and truncated once — `(int)((right-left) * scale + dr.left)`, not
 *    `(int)((right-left) * scale) + dr.left`;
 *  - DDBLT_DDFX (0x800) is set on spr->flags when an fx struct is passed and
 *    cleared when it is not, and DDBLT_WAIT (0x01000000) is always OR-ed in;
 *  - the rect fields are written directly (`dr.left = x - spr->hotX;`) rather
 *    than through `int dx/dy` locals: naming them costs two stack slots and the
 *    frame stops matching.
 */

extern "C" int SpriteBlt(void *spr_, void *target_, int x, int y,
                                               void *psr_, void *fx_, double scale)
{
#define spr ((Surface *)spr_)
#define target ((Surface *)target_)
#define psr ((RECT *)psr_)
#define fx ((DDBLTFX *)fx_)
  RECT full;
  RECT dr;

  if (!psr)
  {
    full.top = 0;
    full.left = 0;
    full.right = spr->w;
    full.bottom = spr->h;
    psr = &full;
  }

  dr.left = x - spr->hotX;
  dr.top = y - spr->hotY;
  if (scale == 1.0f)
  {
    dr.right = psr->right - psr->left + dr.left;
    dr.bottom = psr->bottom - psr->top + dr.top;
  }
  else
  {
    dr.right = (int)((psr->right - psr->left) * scale + dr.left);
    dr.bottom = (int)((psr->bottom - psr->top) * scale + dr.top);
  }
  if (fx) spr->flags |= DDBLT_DDFX;
  else    spr->flags &= ~DDBLT_DDFX;
  return ((LPDIRECTDRAWSURFACE4)target->ddsurf)->Blt(&dr, ((LPDIRECTDRAWSURFACE4)spr->ddsurf), psr, spr->flags | DDBLT_WAIT, fx);
}

#undef spr
#undef target
#undef psr
#undef fx

/* ==== surface_debugdraw.cpp ==== */
/* Surface_debugDraw @0x410644 - 226 B, 94 instructions.  EQUAL(code).
 *
 * A free function taking the surface first: centre = hotspot-adjusted (x,y)
 * plus half the surface size; the corner radius is min(rx,ry) with rx/ry the
 * two halves scaled by the surface's double `scale` (+0x2C) and truncated by
 * __ftol; then GetDC (IDirectDrawSurface4 slot 17) on the owner's back buffer,
 * two SelectObject(GetStockObject(NULL_BRUSH/WHITE_PEN)), RoundRect and
 * ReleaseDC (slot 26), whose HRESULT is the return value.
 *
 * Shape facts the byte stream proves (each was a measured lever):
 *  - `int y2 = y;` up front is what loads the y argument into eax before x;
 *  - x2, hw, dy and hh are NAMED temps in that declaration order: the two
 *    `/ 2` halves are computed once each and stay live (esi = w/2, edi = h/2)
 *    across the two __ftol calls, and writing `sp->w / 2` inline makes BCC32
 *    recompute the division;
 *  - the two centres have a MEMORY home, not a register one, so they are
 *    stored straight after the add (`add edx,esi` / `mov [ebp-0x8],edx`).
 *    An anonymous `struct { int cx, cy; }` is what buys that; with plain
 *    `int cx, cy;` BCC32 keeps cx in edi and spills h/2 instead;
 *  - the sums must be written `hw + x2` / `hh + dy` (second operand first):
 *    that is what makes BCC32 emit `add reg,reg` instead of `lea`;
 *  - the radii are a second anonymous 2-int struct declared AFTER the centre
 *    (that is what puts rx at [ebp-0x10] and ry at [ebp-0xc] and keeps the
 *    freshly computed ry in a register for the compare);
 *  - the radius select is a VALUE ternary over the two addresses with no
 *    named `int *sel`: `*(q.ry > q.rx ? &q.rx : &q.ry)` - naming the pointer
 *    makes it re-derive/rotate the scratch ring and adds an instruction.
 */


int Surface::debugDraw(int x, int y)
{
  int y2 = y;
  int x2 = x - hotX;
  int hw = w / 2;
  struct { int cx, cy; } c;
  c.cx = hw + x2;
  int dy = y2 - hotY;
  int hh = h / 2;
  c.cy = hh + dy;
  struct { int rx, ry; } q;
  q.rx = (int)(hw * scale);
  q.ry = (int)(hh * scale);
  int rad = *(q.ry > q.rx ? &q.rx : &q.ry);
  HDC hdc;
  HRESULT hr = ((HRESULT (__stdcall *)(void *, HDC *))(*(void ***)((Surface *)((UveDX *)owner)->surf28)->ddsurf)[68 / 4])(((Surface *)((UveDX *)owner)->surf28)->ddsurf, &hdc);
  if (hr) return (int)hr;
  SelectObject(hdc, GetStockObject(NULL_BRUSH));
  SelectObject(hdc, GetStockObject(WHITE_PEN));
  RoundRect(hdc, c.cx - q.rx, c.cy - q.ry, c.cx + q.rx, c.cy + q.ry, rad, rad);
  return (int)((HRESULT (__stdcall *)(void *, HDC))(*(void ***)((Surface *)((UveDX *)owner)->surf28)->ddsurf)[104 / 4])(((Surface *)((UveDX *)owner)->surf28)->ddsurf, hdc);
}

/* ==== surface_setanchor.cpp ==== */
/* 0x410728, slot-less Surface method.  The case locals are named hh/ww because
 * the members are `h`/`w` (h is volatile): a local that shadows a member makes
 * BCC32 spill this into a stack frame, which is what defeated the first attempt
 * (66 vs 79 instructions). */
void Surface::setAnchor(int mode)
{
  switch (mode)
  {
  case 1: { int hh = h; hotX = 0; hotY = hh; } break;
  case 2: { int hh = h; int ww = w / 2; hotX = ww; hotY = hh; } break;
  case 3: { int hh = h; int ww = w; hotX = ww; hotY = hh; } break;
  case 4: { int hh = h / 2; hotX = 0; hotY = hh; } break;
  case 5: { int hh = h / 2; int ww = w / 2; hotX = ww; hotY = hh; } break;
  case 6: { int hh = h / 2; int ww = w; hotX = ww; hotY = hh; } break;
  case 7:
  case 0: hotX = 0; hotY = 0; break;
  case 8: { int ww = w / 2; hotX = ww; hotY = 0; } break;
  case 9: { int ww = w; hotX = ww; hotY = 0; } break;
  }
}


/* ==== scclass.cpp ==== */



/* ROUND 8 (merge lane, r7 shape) - THE CHAIN MERGE: the local `Chain` class
 * (UveBase + entries@+0x14 + total@+0x18, ctor row @0x41080C) WAS the
 * shipped's SurfaceChain (viewdecl.h: UveBase + list@+0x14 + count@+0x18 -
 * the same layout, the shipped's RTTI name).  The class is renamed to
 * SurfaceChain (viewdecl definition, already visible in this TU via
 * animator_ctor.cpp) and adopts the 219-B dtor row (was
 * surfacechain_dtor.cpp, unit_main TU) as its destructor.  Effects (r7
 * measured): @$xt$5Chain + @Chain@3 + @$xt$8SlimBase die, the shipped's
 * SurfaceChain record parity is restored, and @SurfaceChain@$bdtr (219 B,
 * the last unplaced shipped row) is placed via @SurfaceChain@3 slot 0.  The
 * ctor body is verbatim (field spellings list/count for entries/total, same
 * offsets/initializers).  Manifest row @Chain@$bctr$qpv17System@AnsiString
 * renamed to the @SurfaceChain@ name.  Get uses the Classes::TList Items
 * property (R8 C3 shape; no apidecl.h in this TU - r7 trap). */

static inline void DestroySurface(void *s)
{
  ((void (__cdecl *)(void *, int))(*(void ***)s)[0])(s, 3);
}
extern "C" void * __fastcall Sprite_Get(void *chain, int index);   /* 0x410EBC */

SurfaceChain::SurfaceChain(void *dx, AnsiString base) : UveBase(dx)
{
  list = new TList;
  ((SurfaceChainX *)this)->load(base);
}

/* R9: SurfaceChain::Get definition deleted - shipped dtor calls Sprite_Get directly. */

/* The 219-B dtor row (0x410914), verbatim from surfacechain_dtor.cpp except
 * the delete vehicle is the surviving polymorphic donor UveBase (the old
 * Surf2/DelTarget vehicles were delete-only empty-virtual classes; recasting
 * to UveBase keeps the deleting-dtor sequence identical - r2 recipe - while
 * @DelTarget@3/@Surf2@3 and their xts never emit).
 * The plain block around the guard+clear is load-bearing (playbook 15z). */
SurfaceChain::~SurfaceChain()
{
  for (int i = 0; i < count; i++)
    delete (Surface *)Sprite_Get(this, i);   /* R35 E1: chain holds Surfaces (a2$p7Surface; viewdecl Surface via basedecl) */   /* R9: shipped dtor calls Sprite_Get @0x410EBC directly (mov edx,i / mov eax,this) */
  { if (list) delete (TList *)list; list = 0; }
}

/* ==== surfacechain_load.cpp ==== */
/* SurfaceChain::load  (SurfaceChain_load) @0x410A34 - 1159 B, 340
 * instructions - instruction-exact on the first build.
 *
 * Shape read off the binary:
 *   __cdecl MEMBER; the EH frame is EBX-relative
 *   (`lea ebx,[ebp-0x88]` + `[ebx+0x1c]` counter, `[ebx+0x10]` state word),
 *   `this` is loaded by VALUE into esi *before* __InitExceptBlockLDTC
 *   (`mov esi,[ebp+8]` at insn 8, no `lea`), the single argument is a by-value
 *   AnsiString at [ebp+0xc] (copy-ctor at 11-13, dtor at the end), the loop
 *   index lives in edi, and the frame is exactly 0x88 bytes.
 *
 * Body (each instruction accounted for):
 *
 *   AnsiString name;                       [ebp-4], zeroed by the inline
 *                                          default ctor (xor edx,edx / mov)
 *   int i = 0;                             edi
 *   name = base + "_" + i + ".bmp";        the chain at -0x8..-0x1c:
 *                                          operator+(base,"_") -> tmp,
 *                                          AnsiString(i) @0x44C090 (the
 *                                          IMPLICIT int->AnsiString
 *                                          conversion, not IntToStr), then
 *                                          operator+ with 0x450DAA ".bmp",
 *                                          then operator= into name.
 *   while (UveFileManager_FindFile(owner->files, name))
 *     -> the condition is rotated to the bottom (0x410C97) with the `jne`
 *        back to the body at 0x410B6D; FindFile @0x41157C returns bool
 *        (`test al,al`) and takes (files, AnsiString by value).
 *   {
 *     list->Add(new Surface(owner, name)); Surface::Surface @0x40F84C,
 *                                          operator new @0x440B10 with
 *                                          `push 0x40` (= sizeof Surface),
 *                                          list->Add @0x433578 is
 *                                          __fastcall (eax=list, edx=item);
 *     i++;
 *     name = base + "_" + i + ".bmp";      second, distinct temp set at
 *                                          -0x24..-0x38 (different scope)
 *   }
 *   Log_Write(owner, "[" + base + "] Loaded total of " + i + " surfaces.");
 *        literals 0x450DB6 "[", 0x450DB8 "] Loaded total of ", 0x450DCB
 *        " surfaces."; the AnsiString form of `+` is 0x44C158 (eax=&lhs,
 *        edx=&rhs, ecx=&dst) and the char* form 0x44C2B4.
 *   if (!i)                                `test edi,edi / jne` over the block
 *     UveDX_FatalError(owner, "SurfaceChain::SurfaceChain()",   [0x450DD6]
 *                 "Could not find any images (tried " + name + ")", -1);
 *                                          [0x450DF3] + name + [0x450E15] ")",
 *                                          hr = -1, UveDX_FatalError @0x41499C
 *                                          (owner, title, msg, hr) cdecl.
 *   count = list->count;                   `mov ecx,[esi+0x14]; mov
 *                                          eax,[ecx+8]; mov [esi+0x18],eax`
 *                                          - the container keeps its count at
 *                                          +0x08 (vptr +0, array +0x04,
 *                                          count +0x08, capacity +0x0C).
 *
 * Class layout used here: LNode (vptr,prev,next) -> UveBase (owner +0x0C,
 * disposed uchar +0x10) -> SurfaceChain (list +0x14, count +0x18).
 *
 * The container at +0x14 is NOT the VCL TList (whose count is at +0x04); it is
 * the game's own growable array (Add @0x433578 does `mov esi,[ebx+8]` /
 * `cmp esi,[ebx+0xc]`).  In the real tree that class already exists, so the
 * only stub this row needs is the container's Add + the three externals.
 */




/* Log_Write via UveDX::log macro */
extern "C" void UveDX_FatalError(void *dx, AnsiString title, AnsiString msg, int hr);   /* apidecl.h */

void __cdecl SurfaceChainX::load(AnsiString base)
{
  AnsiString name;
  int i = 0;
  name = base + "_" + i + ".bmp";
  while (((UveDX *)owner)->fileMgr->FindFile(name))
  {
    ((Classes::TList *)list)->Add(new Surface(owner, name));   /* R9: shipped calls TList::Add @0x433578 directly */
    i++;
    name = base + "_" + i + ".bmp";
  }
  Log_Write(owner, "[" + base + "] Loaded total of " + i + " surfaces.");
  if (!i)
    UveDX_FatalError(owner, "SurfaceChain::SurfaceChain()", "Could not find any images (tried " + name + ")", -1);
  count = list->count;
}

/* R9: SurfList::Grow/Add definitions deleted - the container IS a TList
 * (shipped Add @0x433578, Grow @0x4336EC); the SurfList view is declared-only. */

/* ==== sprite_get.cpp ==== */



extern "C" void * __fastcall Sprite_Get(void *chain, int index)
{
    SurfaceChain *ch = (SurfaceChain*)chain;
    if (index < 0 || index >= ch->count)
        UveDX_FatalError(ch->owner, "SurfaceChain::getSurf()",
                         AnsiString("Requested surface ") + index + ", only " + ch->count + " present", -1);
    return ((Classes::TList *)ch->list)->Items[index];  /* R8 C3: Items property reads via TList::Get @0x433688 (protected member, public property) */
}

/* ==== surfacechain_relink.cpp ==== */
/* 0x411070 is a SurfaceChain method: it renumbers the chain's members. */

void SurfaceChain::relink(char mode, int start, int end)
{
  if (end == -1)
    end = count;
  int last = start + end - 1;
  if (last > count - 1)
    last = count - 1;

  int i = start;
  for (; i < last; i++)
    *(int *)((char *)Sprite_Get(this, i) + 0x14) = (int)Sprite_Get(this, i + 1);

  switch (mode)
  {
  case 0:
    *(int *)((char *)Sprite_Get(this, i) + 0x14) = 0;
    break;
  case 1:
    *(int *)((char *)Sprite_Get(this, i) + 0x14) = (int)Sprite_Get(this, i);
    break;
  case 2:
    *(int *)((char *)Sprite_Get(this, i) + 0x14) = (int)Sprite_Get(this, start);
    break;
  }
}

/* ==== surfacechain.cpp ==== */


void SurfaceChain::setAnchorAll(int mode)
{
  for (int i = 0; i < count; i++)
    ((Surface *)Sprite_Get(this, i))->setAnchor(mode);
}

/* ==== surfacechain_setscale.cpp ==== */
/* 0x411140 SurfaceChain_setScale - 43 B, instruction-exact.
 *
 * Applies one scale to every surface in the chain. The chain getter is a
 * __fastcall helper (chain in eax, index in edx) - with a cdecl call this
 * function needs two extra instructions and can never match. The double is
 * passed on the stack as two dwords and stored verbatim into +0x2C/+0x30.
 */

/* A method, not extern "C" with a self parameter: the shipped body reads the
 * chain at [ebp+8], which is `this`, with the double right after it. */
void SurfaceChain::setScale(double scale)
{
  for (int i = 0; i < count; i++)
  {
    Surface *s = (Surface *)Sprite_Get(this, i);
    s->scale = scale;
  }
}


/* ==== uvefilemanager_dtor.cpp ==== */
/* 0x41116C — UveFileManager scalar constructor (197 B, 59 insns)   [and]
 * 0x411254 — UveFileManager scalar deleting destructor (201 B).
 *
 * Both are instruction-exact with the same class model. The chain was
 * recovered from the constructor, which stores three vptrs (0x4506A8,
 * 0x4506B8, 0x455F28) while the destructor stores only the derived one,
 * because the bases' destructors are empty and inlined.
 *
 *   UveFmBase        vptr @0 (0x4506A8), int f4 @0x04, int f8 @0x08
 *   UveFmBase2       vptr @0 (0x4506B8), int fc @0x0C, char f10 @0x10
 *   UveFileManager   vptr @0 (0x455F28), char pad[4] @0x14,
 *                    AnsiString name @0x18, char f1C @0x1C, TList *files @0x20
 *
 * Both bases need a *virtual* destructor even though the bodies are trivial:
 * that is what makes the constructor emit the three vptr stores and the three
 * `inc [ebp-0xc]` sub-object counter bumps, and what gives the destructor its
 * three counted sub-objects (base, base, AnsiString).
 *
 * Two shape details decided the constructor:
 *  - `LoadDat` takes an AnsiString *by value*, so the call site constructs the
 *    temporary with `AnsiString(int)` and passes the string's data pointer
 *    (`mov ecx,[eax]`, where eax is the temporary). Passing a `const char*`
 *    instead needs `c_str()`, which is `(Data) ? Data : ""` in cstring.h and
 *    adds a branch the binary does not have — and a named local instead of the
 *    temporary adds one extra EH state (0x20) the binary does not have either;
 *  - `f1C` is a byte (`mov BYTE PTR [ecx+0x1C],0`).
 */








UveFileManager::UveFileManager(void *dx) : UveBase(dx)   /* ROUND 5: the UveFmBase2 clone level is gone; UveBase IS the +0x0C/+0x10 base (same stores, same counted sub-objects) */
{
  files = new TList;
  UveFileManager_LoadDat(this, AnsiString(0));
  f1C = 0;
}

UveFileManager::~UveFileManager()
{
  for (int i = 0; i < files->Count; i++)   /* respelt: Count = FCount */
    ::operator delete(files->Items[i]);   /* respelt: Items[i] = Get(i) */
  if (files) delete files;
  files = 0;
}

extern "C" void UveFileManager_free(UveFileManager *p);
/* UveFileManager_free removed */

/* ==== uvefm_loaddat.cpp ==== */
/* 0x411320 UveFileManager::LoadDat(AnsiString) - 450 B.
 * EQUAL(code) + EQUAL(norm), instruction-exact.
 *
 * The fourth and last member of the four-row EH wall (REGALLOC_PLAYBOOK.md 15z).
 * Its tail is what made it the odd one out - the guard is followed by a *store*,
 * not by a clear:
 *
 *     for (...) ::operator delete(fm->entries->Items[i]);
 *     if (path == 0) { fm->packed = 0; fm->path = ""; }
 *     else
 *     {
 *       fm->path = path;
 *       fm->CheckFile(fm->path);
 *       TFileStream *fs = new TFileStream(fm->path, fmOpenRead | fmShareDenyNone);
 *       ... FindDynaInst dispatch, count + entry reads ...
 *       { if (fs) delete fs; }
 *       { fm->packed = 1; }
 *     }
 *
 * **A block around *each* of the last two statements** - not one block around both -
 * is what reproduces the original's three-write tail:
 *
 *     mov WORD [eH],0x2c      ; after the destructor call
 *     mov WORD [eH],0x8       ; <- the null edge lands HERE (je 0x18b)
 *     mov BYTE [ebx+0x14],1   ; packed = 1
 *     mov WORD [eH],0x14      ; the outer (else-branch) region closes
 *
 * One block around both statements puts the store before the 0x8 write
 * (probe/fmld11, store at 0x18b instead of the close); a nested pair
 * (`{ { ... } ... }`, fmld12) and a block around the store only (fmld14) each leave
 * one instruction relocated; two blocks around the *loop plus* both statements
 * (fmld9) move the outer close as well.
 */



#include <new>
/* 0x44C588 is not a game function: it is the 12-byte C++ front end the VCL
 * runtime ships for the Delphi RTL dynamic-method lookup
 *   @System@FindDynaInst$qqrpvi   VCLE35.LIB, member syssupp.cpp
 *   -> @System@@FindDynaInst$qqrv VCL35.LIB, member system.pas (SYSTEM.PAS:3535)
 * The namespace-qualified spelling mangles to exactly that name, and the TU
 * carries the default-library COMENT for vcle35.lib, so the link line is
 * unchanged. */
namespace System { void * __fastcall FindDynaInst(void *Instance, int DynaInst); }

void UveFileManager_LoadDat(UveFileManager *fm, AnsiString path)
{
  for (int i = 0; i < fm->entries->Count; i++)
    ::operator delete(fm->entries->Items[i]);
  if (path == NULL)
  {
    fm->packed = 0;
    fm->path = "";
  }
  else
  {
    fm->path = path;
    fm->CheckFile(fm->path);
    TFileStream *fs = new TFileStream(fm->path, fmOpenRead | fmShareDenyNone);
    ((void (__fastcall *)(void *))System::FindDynaInst(fm->entries, -1))(fm->entries);
    int count;
    fs->Read(&count, 4);
    for (int j = 0; j < count; j++)
    {
      void *e = ::operator new(0x58);
      fs->Read(e, 0x58);
      fm->entries->Add(e);
    }
    { if (fs) delete fs; }
    { fm->packed = 1; }
  }
}

/* ==== uvefm_writewad.cpp ==== */
/* UveFileManager::WriteWad - the WAD-pack writer the shipped image names but
 * whose code ILINK32 dropped.
 *
 * Evidence (shipped .data pool 0x450e54-0x450e6f, between the
 * SurfaceChain::getSurf() literals and the UveDX::checkFile() literals - the
 * file-manager translation unit, between sprite_get and CheckFile in source
 * order):
 *
 *   ", size "  ", offset "  "Writing WAD file "  "."
 *
 * Source order (BCC32 5.3 pools literals by first occurrence in the source
 * text): ", size " is used before ", offset ", and the "Writing WAD file " +
 * name + "." summary line is written last - so the archive writer logged one
 * line per packed entry (name + ", size " + <size> + ", offset " + <offset>)
 * and then the "Writing WAD file <name>." banner.
 *
 * No imm32 in the shipped image references any of the four strings: the
 * function was never linked.  Kept dead here, exactly like the shipped link
 * left it; only the pooled literals are observable (no manifest row).
 */

void UveFileManager::WriteWad(AnsiString name)
{
  long offset = 0;
  for (int i = 0; i < files->Count; i++)
  {
    TFileStream *f = (TFileStream *)files->Items[i];
    Log_Write(owner,   /* fc = the UveFmBase2 clone name for UveBase::owner */
              name + ", size " + IntToStr((int)f->Size) +
              ", offset " + IntToStr((int)offset));
    offset += f->Size;
  }
  Log_Write(owner,   /* fc = the UveFmBase2 clone name for UveBase::owner */ "Writing WAD file " + name + ".");
}

/* ==== ff.cpp ==== */

extern "C" bool UveFileManager_FindFirst(void *mgr, AnsiString name);
bool UveFileManager_FindFirst(void *mgr, AnsiString name)
{
  WIN32_FIND_DATAA findData;
  HANDLE findHandle;
  (void)mgr;
  findHandle = FindFirstFileA(name.c_str(), &findData);
  if (findHandle != INVALID_HANDLE_VALUE)
  {
    FindClose(findHandle);
    return 1;
  }
  return 0;
}

/* ==== uvefm_findfile.cpp ==== */
/* UveFileManager::FindFile @0x41157C - 269 B.  EQUAL(code).
 *
 * A __cdecl MEMBER function: the prologue `mov eax,<EHtbl> / push ebx/esi/edi /
 * mov ebx,[ebp+8] / call __InitExceptBlockLDTC` only comes out when `this` is
 * the hidden first parameter (a free function loads its first argument after
 * the EH init instead).  `name` is a by-value AnsiString (self copy ctor
 * 0x44C008 at entry, dtor 0x44C100 at exit), the TList elements are `char *`
 * (AnsiString(const char *) = 0x44BFD0) and +0x14 is the packed flag.  The
 * return type is `bool` (`mov al,1` / `xor eax,eax`).
 *
 * Two shape facts:
 *  - compare against the RAW operand, `if (name == p)` - NOT
 *    `name == AnsiString(p)`.  With the conversion written out BCC32 hands the
 *    ctor's return value straight to operator== (`mov edx,eax`); with the raw
 *    `char *` operand the compiler builds the temporary itself and addresses
 *    it with a fresh `lea edx,[ebp-4]`, which is what the original does.
 *  - the packed==0 path is an explicit `else`, not a bare fall-through
 *    statement: that emits the dead `mov WORD [eH],8 / jmp <epilogue>` pair at
 *    0x411649 that the binary carries.
 */

extern "C" bool UveFileManager_FindFirst(void *mgr, AnsiString name);


bool UveFileManager::FindFile(AnsiString name)
{

  if (packed)
  {
    char *p;
    for (int i = 0; i < files->Count; i++)
    {
      p = (char *)files->Items[i];
      if (name == p) return true;
    }
    return false;
  }
  else
    return UveFileManager_FindFirst(this, name);
}

/* ==== cf.cpp ==== */



void UveFileManager::CheckFile(AnsiString name)
{
  if (!FindFile(name))
    UveDX_FatalError(owner, "UveDX::checkFile()", "Cannot open file " + name, -1);   /* fc was the UveFmBase2 clone name for UveBase::owner (+0x0C) */
}

/* ==== uvefm_addfile.cpp ==== */
/* UveFileManager_AddFile @0x411758 - 419 B, 141 instructions - EQUAL(code) and
 * EQUAL(norm).
 *
 *   TFileStream *UveFileManager::AddFile(AnsiString name, long *size)
 *   {
 *     CheckFile(fm, name);                       // 0x41168C, cf.cpp
 *     TFileStream *fs;
 *     if (fm->flag14)                            // the name resolved to a file
 *     {
 *       fs = new TFileStream(fm->path, fmOpenRead | fmShareDenyNone);
 *       for (int i = 0; i < fm->files->Count; i++)
 *       {
 *         Entry *e;                              // declared, assigned below
 *         e = (Entry *)fm->files->Items[i];
 *         if (name == e->name)                   // AnsiString vs the raw char[0x50]!
 *         {
 *           if (size) *size = e->size;
 *           fs->Seek(e->offset, soFromBeginning);
 *           break;
 *         }
 *       }
 *     }
 *     else
 *     {
 *       fs = new TFileStream(name, fmOpenRead | fmShareDenyNone);
 *       if (size) *size = fs->Size;
 *     }
 *     if (fm->flag1C)
 *     {
 *       Entry *e = (Entry *)::operator new(0x58);
 *       strcpy(e->name, name.c_str());
 *       e->size = fs->Size;
 *       fm->flag14 = 1;
 *       if (!FindFile(fm, name)) fm->files->Add(e);
 *       fm->flag14 = 0;
 *     }
 *     return fs;
 *   }
 *
 * The row had been sitting at "139 instructions, 4 edit ops" through eight
 * spellings.  Two one-line changes closed it, and both are *declaration* facts
 * rather than expression shapes:
 *
 *  1. `Entry *e;` declared and then ASSIGNED, instead of
 *     `Entry *e = (Entry *)fm->files->Items[i];`.  The initialised form makes
 *     BCC32 emit an extra EH region close (`mov WORD PTR [ebp-0x18],0x8`) before
 *     the AnsiString temporary is built - lever 12d again, in a loop body.
 *     4 edits -> 2.
 *  2. the comparison is `name == e->name`, NOT
 *     `name == AnsiString(e->name)`.  Comparing against the raw `char[0x50]`
 *     makes the compiler build the conversion temporary itself and address it
 *     with a fresh `lea edx,[ebp-4]`; spelling the conversion out hands the
 *     ctor's return value straight to operator== (`mov edx,eax`).  2 edits -> 0.
 *
 * Entry layout: name[0x50], offset +0x50, size +0x54 (0x58 bytes total).
 */

/* archive entry: name[0x50], offset +0x50, size +0x54, total 0x58 */
struct Entry { char name[0x50]; long offset; long size; };



TFileStream *UveFileManager_AddFile(UveFileManager *fm, AnsiString name, long *size)
{
  fm->CheckFile(name);
  TFileStream *fs;
  if (fm->flag14)
  {
    fs = new TFileStream(fm->path, (Word)(fmOpenRead | fmShareDenyNone));
    for (int i = 0; i < fm->files->Count; i++)
    {
      Entry *e;
      e = (Entry *)fm->files->Items[i];
      if (name == e->name)
      {
        if (size) *size = e->size;
        fs->Seek(e->offset, soFromBeginning);
        break;
      }
    }
  }
  else
  {
    fs = new TFileStream(name, (Word)(fmOpenRead | fmShareDenyNone));
    if (size) *size = fs->Size;
  }
  if (fm->flag1C)
  {
    Entry *e = (Entry *)::operator new(0x58);
    strcpy(e->name, name.c_str());
    e->size = fs->Size;
    fm->flag14 = 1;
    if (!fm->FindFile(name)) fm->files->Add(e);
    fm->flag14 = 0;
  }
  return fs;
}

#define IDirectDraw4 CIDirectDraw4
#define IDirectDrawSurface4 CIDirectDrawSurface4
#define IDirectDrawClipper CIDirectDrawClipper


/* ==== uvedx_ctor.cpp ==== */
/* UveDX::UveDX(void *win, char fullscreen, int w, int h, int bpp)
 * @0x4118FC - 1189 B, 415 instructions - instruction-exact.
 *
 * Class chain (validated by the EQUAL(code) dtor row 0x411DA4):
 *   UveBase0 (vptr 0x4506A8, f04, f08)                       +0x04
 *   UveMid0  (vptr 0x4506B8, f0C, f10 byte)                  +0x0C
 *   UveDXBase0 (vptr 0x450644, List14 f14 at +0x14)          +0x14
 *   UveDX    (vptr 0x455F14, win +0x1C ... )                 +0x1C
 * NOTE: the base has NO extra `int f18` - the +0x14 sub-object is eight zeroed
 * bytes (List14) and `win` is at +0x1C; the old model's f18 pushed every field
 * four bytes up and cost the whole member-store chain.
 *
 * Six things decide the match (each measured, most of them one build cycle):
 *  1. THE THREE `new` EXPRESSIONS.  `files`, `primary` and `backbuf` are
 *     `new <Class>(this)` on 0x440B10 = BCC `operator new`, not a helper call
 *     plus a store: that is where the three 4-byte temporaries at [ebp-4],
 *     [ebp-0x28] and [ebp-0x2C] come from, i.e. the 12 missing frame bytes
 *     (EH base -0x50 instead of -0x44) AND the "store to [ebp-x], test, ctor,
 *     reload in both successor blocks" shape.  Without `new` no source spelling
 *     of a named pointer local reproduces either.
 *  2. `timer90` IS A SUB-OBJECT with an inline constructor
 *     (`struct TimerSlot { int f0, f4; TimerSlot() { Timer_SlotInit(this, 0); } }`).
 *     That is what puts the slot's address in a callee-saved register -
 *     `mov esi,[ebx] / push 0 / add esi,0x90 / push esi` - instead of a scratch
 *     `mov edx,[ebx]`, and it rotates the whole member-store chain that follows
 *     (`mov eax,[ebx]` instead of `mov ecx,[ebx]`) back into phase.  Playbook §75.
 *     It must be a NO-ARGUMENT ctor: with `TimerSlot(int)` + `timer90(0)` in the
 *     mem-initialiser list the code is identical but every EH state word is one
 *     level higher (0x2c/0x20 instead of 0x20/0x14 ...), so the whole EH
 *     fingerprint is off by 0xc.
 *  3. the 5 byte flags at +0x3C..+0x40 are five separate `flags[i] = c` stores
 *     (1,1,1,0,0), and `f74 = f70 = 0;` - the chained assignment is what makes
 *     the two neighbouring stores share one `xor` (§77).  `f70 = f74 = 0`
 *     reverses the store order.
 *  4. `ddraw` is declared WITHOUT an initialiser (`IDirectDraw1 *ddraw;`): the
 *     binary passes &ddraw to DirectDrawCreate with no preceding zero store.
 *  5. `int hr` is a function-scope local that lives in esi; `DDPIXELFORMAT pf`
 *     is declared at its use (frame slot [ebp-0x74], dwGBitMask at -0x60).
 *  6. the four FatalError sites pass RAW string literals: BCC builds the two
 *     AnsiString temporaries itself in argument order (msg at [ebp-8] first,
 *     title at [ebp-0xC] second), which is the §13b/§74b "raw operand" rule.
 *
 * Symbols it needs (see stubs.cpp): UveDX_FatalError, Timer_SlotInit,
 * Form_GetClientWidth/Height/Handle (__fastcall), Surface_CreatePrimary/Back,
 * Viewport_ResetToFull, UveDX_setDisplayMode, DirectDrawCreate, memset.
 */


extern "C" void UveDX_FatalError(void *dx, AnsiString title, AnsiString msg, int hr);   /* apidecl.h */
/* R17: local Timer_SlotInit decl deleted - canonical header carries it */
/* TControl/TWinControl come from <vcl.h> and resolve to VCL35.LIB
 * (`@TControl@GetClientWidth$qqrv`, `@TWinControl@GetHandle$qqrv`). */





/* ---- the two objects this ctor allocates, sized so `new` pushes 0x24/0x40 --- */
/* ROUND 5 (merge lane): the Surf/Surface split is merged - viewdecl.h's one
 * `Surface` class replaces BOTH local views (the declared-only 0x40 Surf
 * allocation vehicle and the padded Surface member view).  Its layout is
 * identical: UveBase 0x0..0x13 (vptr, prev/next, owner@+0x0C, disposed),
 * self/next@+0x14, w/h/hotX/hotY, f40/frames@+0x28, scale@+0x2C,
 * flags@+0x34 (the old view's `f34`), ddsurf@+0x38 (the old `surf`),
 * clipper@+0x3C - sizeof 0x40, so the `new` push stays 0x40.  The (dx)
 * ctor overload (surfclass.cpp's 178-B row, the shipped's 0x40F798) and the
 * createBack/createPrimary declarations now come from viewdecl.h; the old
 * unused `Surface(void *owner)` declaration is gone (r4 had already deleted
 * its definition). */

/* ROUND 5 (merge lane), take 2: viewdecl.h CANNOT be included here - it also
 * declares a `UveDX` view (line ~103) which clashes with this file's own
 * class UveDX.  Instead a local DECLARED-ONLY, NON-POLYMORPHIC view of the
 * merged `Surface` class: same name (so the member manglings bind to the
 * real comdats - the (dx) ctor @Surface@$bctr$qpv is surfclass.cpp's 178-B
 * row, the shipped's 0x40F798), same 0x40 size (the `new` push), same field
 * offsets (flags +0x34, ddsurf +0x38).  No virtual dtor declaration: this
 * TU never deletes a Surface* (UveDX_dtor's `delete primary/backbuf` happens
 * in uvedx_dtor.cpp's own view), so BCC32 emits NO class record from this
 * view - nothing to race with unit_game1x's viewdecl.h copy. */

/* R17 V1: the local declared-only Surface above is RETAINED (R14a: polymorphic Surface here costs +32 B .text) */

/* minimal DirectDraw1 (only QueryInterface is used, which is slot 0) */
typedef struct IDirectDraw1Vtbl
{
  HRESULT (__stdcall *QueryInterface)(void *, const void *, void **);
} IDirectDraw1Vtbl;
struct IDirectDraw1 { IDirectDraw1Vtbl *lpVtbl; };

/* IID_IDirectDraw4 {9C59509A-39BD-11D1-8C4A-00C04FD930C5}: an extern reference
 * resolved from DX7's dxguid.lib, exactly like the shipped link did (the real
 * GUID bytes sit at ship .data 0x456048, referenced from this ctor at
 * 0x411B08).  The old zero-filled static array left the QueryInterface call
 * passing 16 zero bytes - the exe could never reach IDirectDraw4 at run
 * time, and no GUID member was pulled into .data. */
typedef struct tagDXGUID { unsigned long d1; unsigned short d2, d3;
  unsigned char d4[8]; } DXGUID;


/* ROUND 5 (merge lane): the UveBase0/UveMid0/UveDXBase0 chain and its List14
 * member are DELETED.  All three levels were layout-clones of the real root
 * chain (UveBase0 = LNode: two zero-initialised ints at +0x04/+0x08; UveMid0
 * = UveBase default-constructed: +0x0C owner=0, +0x10 byte 0; UveDXBase0 =
 * UveListOwner: the 8-byte two-int member at +0x14 - our List14 vs the real
 * P anchor, both `inline a(0),b(0) ctor + out-of-line dtor`).  The SHIPPED's
 * UveDX ctor chain IS root -> UveBase -> UveListOwner -> UveDX: its row
 * stores the 0x4506A8/0x4506B8/0x450644 vptrs - the SAME root/UveBase/
 * UveListOwner records its World_ctor and UveFileManager ctor reuse.  With
 * UveDX : UveListOwner the instruction stream is unchanged: same four vptr
 * stores, same field-init stores, same four counted sub-objects (LNode,
 * UveBase, P, UveListOwner - see the dtor UveListOwner gains in
 * worlddecl.h).  Three ours-only DCU-compat records stop being emitted. */

/* the timer slot: a sub-object with an inline no-argument ctor (§75) */
/* R17: local TimerSlot DELETED - canonical TimerSlotUV is the one timer-slot type. */

/* R17 V1: local class UveDX DELETED - viewdecl.h UveDX above. */

/* vtable slot +0x04.  Timer1Timer calls uve->Tick(); in the shipped image that
 * slot is 0x414AA0, whose body is the member UveDX::Tick() owned by
 * uvedx_tick.cpp - only the declaration is here, so this unit's table slot
 * resolves to the other unit's definition. */

UveDX::UveDX(void *win_, char fullscreen_, int w_, int h_, int bpp_) : UveListOwner()   /* R17 V1: derived viewdecl (restored) */
{
  int hr;
  IDirectDraw1 *ddraw;
  form = win_;   /* R17 V1: ctor-view win@+0x1C == viewdecl form */
  fullscreen = (unsigned char)fullscreen_;
  width = w_;
  height = h_;
  bpp = bpp_;
  f98 = 0;   /* R17 V1: viewdecl pad98 renamed f98 (see viewdecl edit) */
  f2C = 0;   /* R17 V1: bg44 == f2C +0x2C */
  surf24 = 0;   /* R17 V1: primary == surf24 +0x24 */
  surf28 = 0;   /* R17 V1: backbuf == surf28 +0x28 */
  surf2 = 0;
  input = 0;   /* R17 V1: surf3 == input +0x34 */
  fileMgr = new UveFileManager(this);   /* R17 V1: files == fileMgr +0x38 */
  f3C = 1;   /* R17 V1: flags[0..4] at +0x3C..+0x40 respelled */
  b3D = 1;
  pad3E[0] = 1;
  f3F = 0;
  f40 = 0;
  f44 = 0;
  device = 0;
  f64 = 0;
  f60 = 0;
  f68 = 0;
  tick108 = 0;
  f74 = f70 = 0;
  f54 = 0;
  scroll = 0;   /* R17 V1: f58 == scroll +0x58 */
  if (!fullscreen)
  {
    width = ((TWinControl *)form)->ClientWidth;
    height = ((TWinControl *)form)->ClientHeight;
  }
  hr = DirectDrawCreate(0, (LPDIRECTDRAW *)&ddraw, 0);
  if (hr)
    UveDX_FatalError(this, "UveDX::UveDX()", "Cannot create DirectDraw object", hr);
  hr = ddraw->lpVtbl->QueryInterface(ddraw, &IID_IDirectDraw4, (void **)&device);
  if (hr)
    UveDX_FatalError(this, "UveDX::UveDX()",
      "Cannot get DirectDraw interface (you are probably using a DirectX version older than v6.0)", hr);
  if (fullscreen)
  {
    hr = ((IDirectDraw4 *)device)->lpVtbl->SetCooperativeLevel(device, ((TWinControl *)form)->Handle, 0x11);
    if (hr)
      UveDX_FatalError(this, "UveDX::UveDX()",
        "Cannot set cooperative mode (probably another application is running in the fore/background)", hr);
  }
  else
  {
    hr = ((IDirectDraw4 *)device)->lpVtbl->SetCooperativeLevel(device, ((TWinControl *)form)->Handle, 8);
    if (hr)
      UveDX_FatalError(this, "UveDX::UveDX()",
        "Cannot set cooperative mode (probably another application is running in the fore/background)", hr);
  }
  UveDX_setDisplayMode((UveDX *)this, width, height, bpp);
  surf24 = new Surface(this);   /* R17 V1: primary == surf24 */
  surf28 = new Surface(this);
  ((Surface *)surf24)->createPrimary();
  ((Surface *)surf28)->createBack();
  ((Surface *)surf24)->flags = 0;
  ((Surface *)surf28)->flags = 0;
  resetViewport(0);
  DDPIXELFORMAT pf;
  memset(&pf, 0, sizeof pf);
  pf.dwSize = 0x20;
  ((IDirectDrawSurface4 *)((Surface *)surf28)->ddsurf)->lpVtbl->GetPixelFormat((IDirectDrawSurface4 *)((Surface *)surf28)->ddsurf, &pf);
  if (pf.dwGBitMask == 0x3e0)
    pixfmt = 0x22b;
  else if (pf.dwGBitMask == 0x7e0)
    pixfmt = 0x235;
  else
    pixfmt = 0;
}
/* out-of-line dtor lives in uvedx_dtor.cpp */
/* out-of-line dtor lives in uvedx_dtor.cpp */

/* ROUND 4 (merge-lane, the stub-race fix): the two 43-B view-ctor
 * definitions are DELETED - they were winning the OMF duplicate-comdat
 * races against the real row bodies (@UveFileManager::$bctr$qpv 197 B in
 * unit_tlist3's TU via uvefilemanager_dtor.cpp; @Surf::$bctr$qpv 178 B,
 * surfclass.cpp, same TU), so the exe placed 43-B stubs where the shipped
 * carries the real constructors.  Declared, not defined: the UveDX_ctor row's
 * `new` calls bind to the real comdats now (call targets are address-
 * normalized in the gates; the push sizes are unchanged: 0x24 / 0x40).  The
 * ctor fix also CASCADES: the 197-B body stores the UveFileManager vtable
 * (record+0xC, shipped 0x455F28), whose slot-0 is the 201-B dtor - so BOTH
 * UveFileManager rows place (measured in the scratch link). */

/* ==== uvedx_dtor.cpp ==== */
/* UveDX_dtor (scalar deleting destructor) @0x411DA4 - 543 B.
 * Chain: UveBase(vptr 0x4506A8, f04,f08) -> UveMid(0x4506B8, f0C, f10) ->
 *        UveDXBase(0x450644, f14 = member object, f18) -> UveDX(0x455F14).
 * Body: 5 polymorphic member deletes (+0x38 files, +0x30 surf2, +0x34 surf3,
 * +0x28 backbuf, +0x24 primary), then the DirectDraw device block on +0x20
 * (SetCooperativeLevel(GetHandle(win), DDSCL_NORMAL) + fatal error + Release),
 * then the flags&1 operator delete tail.
 */

extern "C" void UveDX_FatalError(void *dx, AnsiString title, AnsiString msg, int hr);   /* apidecl.h */
/* VCL: @TWinControl@GetHandle$qqrv via <vcl.h> */

/* R35 E1: TU-local derived views for the five member deletes (delplayer
 * pattern: declared-only virtual dtors -> @$xt$a2$p<Cls> emission in this TU,
 * deleting-dtor call shape static-type-independent). */






/* ROUND 5 (merge lane): this dtor-view chain (UveBase0/UveMid0/UveDXBase0 +
 * the ChainObj +0x14 member) is DELETED together with uvedx_ctor.cpp's copy -
 * UveDX now derives from the REAL UveListOwner (worlddecl.h), whose P anchor
 * IS the +0x14 8-byte sub-object this dtor destroys.  The member-destruction
 * call stays a direct call (P's dtor is out-of-line in timer.cpp, ChainObj's
 * was out-of-line here - same call shape, masked target); the counted
 * sub-objects stay four (P, UveListOwner - it gains a declared dtor this
 * round, UveBase, LNode).  The five polymorphic member deletes below recast
 * to UveListOwner, the surviving polymorphic donor (r2's delete-recast
 * recipe: the deleting-dtor call is static-type-independent). */
/* R17 V1: local class UveDX DELETED - viewdecl.h UveDX above. */

UveDX::~UveDX()
{
  {
    if (files) delete (UveFileManager *)files;   /* R35 E1: shipped static type (a2$p14UveFileManager) */
    files = 0;
  }
  if (surf2)  delete (UveSound *)surf2;   /* R35 E1: surf2 = sound system (a2$p8UveSound) */
  surf2 = 0;
  if (input)  delete (UveInput *)input;   /* R35 E1: input slot (a2$p8UveInput) */
  input = 0;   /* R17 V1: surf3 == input */
  if (surf28) delete (Surface *)surf28;   /* R35 E1: backbuf surface (a2$p7Surface) */
  surf28 = 0;   /* R17 V1: backbuf == surf28 */
  if (surf24) delete (Surface *)surf24;   /* R35 E1: primary surface (a2$p7Surface) */
  surf24 = 0;   /* R17 V1: primary == surf24 */
  int hr;
  if (device)
  {
    hr = ((IDirectDraw4 *)device)->lpVtbl->SetCooperativeLevel(device, ((TWinControl *)form)->Handle, 8);   /* R17 V1 */
    if (hr)
      UveDX_FatalError(this, "UveDX::UveDX()", "Cannot set cooperative mode upon destruction", hr);
    ((IDirectDraw4 *)device)->lpVtbl->Release(device);
  }
}
/* ROUND 5: ChainObj::~ChainObj(){} is deleted with the class - the +0x14
 * sub-object's dtor is now P::~P (out-of-line in timer.cpp); the
 * member-destruction call in ~UveDX is the same direct call shape. */
#undef IDirectDraw4
#undef IDirectDrawSurface4
#undef IDirectDrawClipper


/* ==== uvesoundsys.cpp ==== */

/* 0x412028 installs the sound system on this UveDX, so it is a UveDX method. */
void UveDX::createSoundSys()
{
  surf2 = new UveSound(this);
}

/* ==== uveinput_create.cpp ==== */
extern "C" void UveInput_create(void *dx_, int arg)   /* apidecl.h */
{
#define dx ((UveDX *)dx_)
  dx->input = (unsigned char *)new UveInput(dx, arg);
#undef dx
}
#define IDirectDraw4 CIDirectDraw4
#define IDirectDrawSurface4 CIDirectDrawSurface4
#define IDirectDrawClipper CIDirectDrawClipper


/* ==== uvedx_setdisplaymode.cpp ==== */
/* UveDX_setDisplayMode @0x412110 - 550 B, 171 instructions, instruction-exact.
 *
 * Fullscreen-only mode switch. The body is one flattish block; what makes it
 * exact is *which expression* feeds each argument:
 *
 *   void UveDX_setDisplayMode(UveDX *dx, int w, int h, int bpp)
 *   {
 *     if (!dx->fullscreen) return;                       // +0x5C
 *     dx->width = w; dx->height = h; dx->bpp = bpp;      // +0x48/+0x4C/+0x50
 *     HRESULT hr = ((IDirectDraw4 *)dx->device)->lpVtbl->SetDisplayMode((IDirectDraw4 *)dx->device, dx->width, dx->height, dx->bpp, 0, 0);
 *     if (hr)
 *       UveDX_FatalError(dx, "UveDX::setDisplayMode()",
 *                        AnsiString("Cannot set video mode ") + dx->width + "x"
 *                        + dx->height + "x" + dx->bpp, hr);
 *   }
 *
 * Three calibration facts:
 *
 *  - the SetDisplayMode arguments are the *members*, not the parameters. The
 *    first two are reloaded from +0x48/+0x4C, but the third is pushed straight
 *    out of eax - the value that was just stored, i.e. BCC32 CSEs `dx->bpp`
 *    with the `dx->bpp = bpp` store. Writing `bpp` in the call instead makes
 *    the parameter live across the virtual call and costs a callee-saved
 *    register (it lands in esi), which breaks the prologue;
 *  - the same members are re-read at the error site (the virtual call
 *    invalidates the CSE), so those loads are plain `mov edx,[ebx+0x48]` etc.;
 *  - the message is an explicit `AnsiString(int)` temporary per number,
 *    concatenated with `operator+`; BCC32 builds the *right* operand of the
 *    first `+` (AnsiString(width)) before the `"Cannot set video mode "`
 *    temporary, and the accumulator then alternates with the literal "x".
 *
 * Only ebx and esi are saved, and the EH table load precedes the pushes -
 * both fall out for free once the parameter is no longer live across the COM
 * call.
 */



extern "C" void UveDX_setDisplayMode(UveDX *dx, int w, int h, int bpp);
void UveDX_setDisplayMode(UveDX *dx, int w, int h, int bpp)
{
  if (!dx->fullscreen) return;
  dx->width = w;
  dx->height = h;
  dx->bpp = bpp;
  HRESULT hr = ((IDirectDraw4 *)dx->device)->lpVtbl->SetDisplayMode((IDirectDraw4 *)dx->device, dx->width, dx->height, dx->bpp, 0, 0);
  if (hr)
    UveDX_FatalError(dx, "UveDX::setDisplayMode()",
                     AnsiString("Cannot set video mode ") + dx->width + "x" + dx->height + "x" + dx->bpp, hr);
}
#undef IDirectDraw4
#undef IDirectDrawSurface4
#undef IDirectDrawClipper


/* ==== uvedx_hresulttostring.cpp ==== */


void UveDX::HResultToString(AnsiString ctx, AnsiString msg, HRESULT hr)
{
  AnsiString desc;
  switch (hr)
  {

  case 0x00000000: desc = "The request completed successfully."; break;
  case 0x88760005: desc = "The object has already been initialized."; break;
  case 0x8876023E: desc = "A DirectDrawClipper object is attached to a source surface that has passed into a call to the IDirectDrawSurface4::BltFast method."; break;
  case 0x8876000A: desc = "A surface cannot be attached to another requested surface."; break;
  case 0x88760014: desc = "A surface cannot be detached from another requested surface."; break;
  case 0x88760249: desc = "Windows can not create any more device contexts (DCs), or a DC was requested for a palette-indexed surface when the surface had no palette and the display mode was not palette-indexed (in this case DirectDraw cannot select a proper palette into the DC)."; break;
  case 0x88760247: desc = "Primary and 3-D surfaces, or surfaces that are implicitly created, cannot be duplicated."; break;
  case 0x887601B3: desc = "Access to this surface is refused because an attempt was made to lock the primary surface without DCI support."; break;
  case 0x88760280: desc = "An attempt to page lock a surface failed. Page lock will not work on a display-memory surface or an emulated primary surface."; break;
  case 0x88760294: desc = "An attempt to page unlock a surface failed. Page unlock will not work on a display-memory surface or an emulated primary surface."; break;
  case 0x88760237: desc = "An attempt was made to set a clip list for a DirectDrawClipper object that is already monitoring a window handle."; break;
  case 0x88760190: desc = "No source color key is specified for this operation."; break;
  case 0x88760028: desc = "No support is currently available."; break;
  case 0x8876026C: desc = "A device context (DC) has already been returned for this surface. Only one DC can be retrieved for each surface."; break;
  case 0x887602BB: desc = "Surfaces created by one DirectDraw device cannot be used directly by another DirectDraw device."; break;
  case 0x88760232: desc = "A DirectDraw object representing this driver has already been created for this process."; break;
  case 0x88760037: desc = "An exception was encountered while performing the requested operation."; break;
  case 0x88760245: desc = "An attempt was made to set the cooperative level when it was already set to exclusive."; break;
  case 0x887602B3: desc = "The data has expired and is therefore no longer valid."; break;
  case 0x80004005: desc = "There is an undefined error condition."; break;
  case 0x8876005A: desc = "The height of the provided rectangle is not a multiple of the required alignment."; break;
  case 0x8876023B: desc = "The DirectDraw cooperative level window handle has already been set. It cannot be reset while the process has surfaces or palettes created."; break;
  case 0x8876023A: desc = "DirectDraw is prevented from restoring state because the DirectDraw cooperative level window handle has been subclassed."; break;
  case 0x8876024C: desc = "The surface cannot be restored because it is an implicitly created surface."; break;
  case 0x8876005F: desc = "The primary surface creation request does not match with the existing primary surface."; break;
  case 0x88760064: desc = "One or more of the capability bits passed to the callback function are incorrect."; break;
  case 0x8876006E: desc = "DirectDraw does not support the provided clip list."; break;
  case 0x88760231: desc = "The globally unique identifier (GUID) passed to the DirectDrawCreate function is not a valid DirectDraw driver identifier."; break;
  case 0x88760078: desc = "DirectDraw does not support the requested mode."; break;
  case 0x88760082: desc = "DirectDraw received a pointer that was an invalid DirectDraw object."; break;
  case 0x80070057: desc = "One or more of the parameters passed to the method are incorrect."; break;
  case 0x88760091: desc = "The pixel format was invalid as specified."; break;
  case 0x88760243: desc = "The position of the overlay on the destination is no longer legal."; break;
  case 0x88760096: desc = "The provided rectangle was invalid."; break;
  case 0x88760209: desc = "The specified stream contains invalid data."; break;
  case 0x88760250: desc = "The specified stream contains invalid data."; break;
  case 0x887600A0: desc = "One or more surfaces are locked, causing the failure of the requested operation."; break;
  case 0x887602B2: desc = "There is more data available than the specified buffer size can hold."; break;
  case 0x887600AA: desc = "No 3-D hardware or emulation is present."; break;
  case 0x887600B4: desc = "No alpha acceleration hardware is present or available, causing the failure of the requested operation."; break;
  case 0x8876023F: desc = "No blitter hardware is present."; break;
  case 0x887600CD: desc = "No clip list is available."; break;
  case 0x88760238: desc = "No DirectDrawClipper object is attached to the surface object."; break;
  case 0x887600D2: desc = "The operation cannot be carried out because no color-conversion hardware is present or available."; break;
  case 0x887600D7: desc = "The surface does not currently have a color key."; break;
  case 0x887600DC: desc = "The operation cannot be carried out because there is no hardware support for the destination color key."; break;
  case 0x887600D4: desc = "A create function is called without the IDirectDraw4::SetCooperativeLevel method being called."; break;
  case 0x8876024A: desc = "No DC has ever been created for this surface."; break;
  case 0x88760240: desc = "No DirectDraw raster operation (ROP) hardware is available."; break;
  case 0x88760233: desc = "Hardware-only DirectDraw object creation is not possible; the driver does not support any hardware."; break;
  case 0x887600DE: desc = "DirectDraw support is not possible with the current display driver."; break;
  case 0x88760235: desc = "Software emulation is not available."; break;
  case 0x887600E1: desc = "The operation requires the application to have exclusive mode, but the application does not have exclusive mode."; break;
  case 0x887600E6: desc = "Flipping visible surfaces is not supported."; break;
  case 0x8876025A: desc = "An attempt was made to create or set a device window without first setting the focus window."; break;
  case 0x887600F0: desc = "No GDI is present."; break;
  case 0x88760239: desc = "Clipper notification requires a window handle, or no window handle has been previously set as the cooperative level window handle."; break;
  case 0x8876024F: desc = "The operation cannot be carried out because no mipmap capable texture mapping hardware is present or available."; break;
  case 0x887600FA: desc = "The operation cannot be carried out because no mirroring hardware is present or available."; break;
  case 0x88760276: desc = "An attempt was made to allocate non-local video memory from a device that does not support non-local video memory."; break;
  case 0x88760258: desc = "The device does not support optimized surfaces."; break;
  case 0x88760242: desc = "The IDirectDrawSurface4::GetOverlayPosition method is called on an overlay that the IDirectDrawSurface4::UpdateOverlay method has not been called on to establish a destination."; break;
  case 0x88760104: desc = "The operation cannot be carried out because no overlay hardware is present or available."; break;
  case 0x8876023C: desc = "No palette object is attached to this surface."; break;
  case 0x8876023D: desc = "There is no hardware support for 16- or 256-color palettes."; break;
  case 0x88760118: desc = "The operation cannot be carried out because no appropriate raster operation hardware is present or available."; break;
  case 0x88760122: desc = "The operation cannot be carried out because no rotation hardware is present or available."; break;
  case 0x88760136: desc = "The operation cannot be carried out because there is no hardware support for stretching."; break;
  case 0x8876013C: desc = "The DirectDrawSurface object is not using a 4-bit color palette and the requested operation requires a 4-bit color palette."; break;
  case 0x8876013D: desc = "The DirectDrawSurface object is not using a 4-bit color index palette and the requested operation requires a 4-bit color index palette."; break;
  case 0x88760140: desc = "The DirectDrawSurface object is not using an 8-bit color palette and the requested operation requires an 8-bit color palette."; break;
  case 0x88760244: desc = "An overlay component is called for a non-overlay surface."; break;
  case 0x8876014A: desc = "The operation cannot be carried out because no texture-mapping hardware is present or available."; break;
  case 0x88760246: desc = "An attempt has been made to flip a surface that cannot be flipped."; break;
  case 0x887600FF: desc = "The requested item was not found."; break;
  case 0x800401F0: desc = "An attempt was made to call an interface method of a DirectDraw object created by CoCreateInstance before the object was initialized."; break;
  case 0x88760259: desc = "An attempt was made to call an interface method of a DirectDraw object created by CoCreateInstance before the object was initialized."; break;
  case 0x88760248: desc = "An attempt is made to unlock a surface that was not locked."; break;
  case 0x887602A8: desc = "An attempt is made to page unlock a surface with no outstanding page locks."; break;
  case 0x8876024D: desc = "An attempt is made to page unlock a surface with no outstanding page locks."; break;
  case 0x8876014F: desc = "The operation cannot be carried out because there is no hardware support for vertical blank synchronized operations."; break;
  case 0x88760154: desc = "The operation to create a z-buffer in display memory or to perform a blit using a z-buffer cannot be carried out because there is no hardware support for z-buffers."; break;
  case 0x8876015E: desc = "The overlay surfaces cannot be z-layered based on the z-order because the hardware does not support z-ordering of overlays."; break;
  case 0x88760168: desc = "The hardware needed for the requested operation has already been allocated."; break;
  case 0x8007000E: desc = "DirectDraw does not have enough memory to perform the operation."; break;
  case 0x8876017C: desc = "DirectDraw does not have enough display memory to perform the operation."; break;
  case 0x8876010E: desc = "Operation could not be carried out because the source and destination rectangles are on the same surface and overlap each other."; break;
  case 0x8876017E: desc = "The hardware does not support clipped overlays."; break;
  case 0x88760180: desc = "An attempt was made to have more than one color key active on an overlay."; break;
  case 0x88760241: desc = "The IDirectDrawSurface4::GetOverlayPosition method is called on a hidden overlay."; break;
  case 0x88760183: desc = "Access to this palette is refused because the palette is locked by another thread."; break;
  case 0x88760234: desc = "This process has already created a primary surface."; break;
  case 0x88760236: desc = "The region passed to the IDirectDrawClipper::GetClipList method is too small."; break;
  case 0x8876019A: desc = "An attempt was made to attach a surface to another surface to which it is already attached."; break;
  case 0x887601A4: desc = "An attempt was made to make a surface a dependency of another surface to which it is already dependent."; break;
  case 0x887601AE: desc = "Access to the surface is refused because the surface is locked by another thread."; break;
  case 0x887601B8: desc = "Access to the surface is refused because the surface is obscured."; break;
  case 0x887601C2: desc = "Access to the surface is refused because the surface memory is gone. Call the IDirectDrawSurface4::Restore method on this surface to restore the memory associated with it."; break;
  case 0x887601CC: desc = "The requested surface is not attached."; break;
  case 0x887601D6: desc = "The height requested by DirectDraw is too large."; break;
  case 0x887601E0: desc = "The size requested by DirectDraw is too large. However, the individual height and width are valid sizes."; break;
  case 0x887601EA: desc = "The width requested by DirectDraw is too large."; break;
  case 0x80004001: desc = "The operation is not supported."; break;
  case 0x887601FE: desc = "The FourCC format requested is not supported by DirectDraw."; break;
  case 0x88760208: desc = "The bitmask in the pixel format requested is not supported by DirectDraw."; break;
  case 0x8876024E: desc = "The display is currently in an unsupported mode."; break;
  case 0x88760219: desc = "A vertical blank is in progress."; break;
  case 0x887602B7: desc = "The video port is not active."; break;
  case 0x8876021C: desc = "The previous blit operation that is transferring information to or from this surface is incomplete."; break;
  case 0x8876024B: desc = "This surface cannot be restored because it was created in a different mode."; break;
  case 0x88760230: desc = "The provided rectangle was not horizontally aligned on a required boundary."; break;
  case 0x8878000A: desc = "The request failed because resources, such as a priority level, were already in use by another caller."; break;
  case 0x88780082: desc = "The object is already initialized."; break;
  case 0x88780064: desc = "The specified wave format is not supported."; break;
  case 0x88780096: desc = "The buffer memory has been lost and must be restored."; break;
  case 0x8878001E: desc = "The control (volume, pan, and so forth) requested by the caller is not available."; break;
  case 0x88780032: desc = "This function is not valid for the current state of this object."; break;
  case 0x80040110: desc = "The object does not support aggregation."; break;
  case 0x88780078: desc = "No sound driver is available for use."; break;
  case 0x80004002: desc = "The requested COM interface is not available."; break;
  case 0x887800A0: desc = "Another application has a higher priority level, preventing this call from succeeding"; break;
  case 0x88780046: desc = "The caller does not have the priority level required for the function to succeed."; break;
  case 0x887800AA: desc = "The IDirectSound::Initialize method has not been called or has not been called successfully before other methods were called."; break;
  default: desc = "No description"; break;
  }
  MessageBoxA(((TWinControl *)form)->Handle, ("Function " + ctx + " failed with error: '" + msg
     + "', error code: " + (int)hr + " (" + desc + ")").c_str(), "UveDX Error", 0x10010);
}
#define IDirectDraw4 CIDirectDraw4
#define IDirectDrawSurface4 CIDirectDrawSurface4
#define IDirectDrawClipper CIDirectDrawClipper


/* ==== uve_fatalerror.cpp ==== */
/* 0x41499C UveDX_FatalError - 119 B, instruction-exact.
 *
 * Windowed path: restore cooperative level on the form handle (the form is
 * looked up with a __fastcall helper taking the HWND in eax). Then the four
 * argument error reporter, the fatal flag, and exit(-1).
 *
 * The argument INLINING matters: the helper must be written inside the call so
 * that the flags constant (8) is pushed before the form lookup runs.
 */

/* VCL: @TWinControl@GetHandle$qqrv via <vcl.h> */

extern "C" void UveDX_FatalError(void *dx_, AnsiString title, AnsiString msg, int hr)
{
#define dx ((UveDX *)dx_)
  if (dx->fullscreen)
  {
    ((IDirectDraw4 *)dx->device)->lpVtbl->SetCooperativeLevel((IDirectDraw4 *)dx->device, ((TWinControl *)dx->form)->Handle, 8);
  }
  dx->HResultToString(title, msg, hr);
  dx->f40 = 1;
  ExitProcess(0xFFFFFFFF);
}

#undef dx
#undef IDirectDraw4
#undef IDirectDrawSurface4
#undef IDirectDrawClipper


/* ==== uvedx_wait.cpp ==== */
/* 0x414A44 UveDX_wait - 90 B, 40 instructions.  EQUAL(code) + EQUAL(norm).
 *
 *   void UveDX_wait(UveDX *dx, int ms)
 *   {
 *     int n = ms / 100;
 *     bool stop;                                     // declared once, at function scope
 *     for (int i = 0; i < n; i++)
 *     {
 *       if (dx->input)                               // +0x34
 *       {
 *         ((UveInput *)dx->input)->poll();
 *         if ((stop = ((((UveInput *)dx->input)->keys[1] & 0x80) != 0 &&
 *                      (((UveInput *)dx->input)->prev[1] & 0x80) == 0)))
 *           break;
 *       }
 *       Sleep(100);
 *     }
 *   }
 *
 * The load-bearing detail is that the flag is assigned **inside** the condition:
 * `if ((stop = ...))`.  Then this compiler materialises it in the byte register
 * and tests that byte (`test dl,dl`), which is what the binary does.  A plain
 * `bool stop = ...; if (stop) break;` instead promotes the value and emits
 * `mov eax,edx / test al,al` - one instruction more, and 20 spellings measured
 * flat (playbook 20a, 35, 37) before this one.
 */



extern "C" void UveDX_wait(UveDX *dx, int ms);

extern "C" void UveDX_wait(UveDX *dx, int ms)
{
  int n = ms / 100;
  bool stop;
  for (int i = 0; i < n; i++)
  {
    if (dx->input)
    {
      ((UveInput *)dx->input)->poll();
      if ((stop = ((((UveInput *)dx->input)->keys[1] & 0x80) != 0 &&
                   (((UveInput *)dx->input)->prev[1] & 0x80) == 0)))
        break;
    }
    Sleep(100);
  }
}

/* ==== uvedx_tick.cpp ==== */

/* First probe for 0x414AA0 UveDX_tick (372 B, 131 insns), reconstructed from the
 * disassembly - the pending note's model elides the debug-overlay body.
 *
 *   if (f40) return;                       +0x40 fatal
 *   f78 = Timer_NowGlobal();               +0x78
 *   if (!f74 || !f3F) f74 = f78;           +0x74 last, +0x3F reset
 *   f70 = f78 - f74;                       +0x70 delta
 *   f74 = f78;
 *   f64 = Timer_Elapsed(&f90);             +0x64, timer object +0x90
 *   if (f3C) {                             +0x3C debug overlay
 *     if (f2C) { f2C->f34 = 0; SpriteBlt(f2C, f28, 0,0,0,0, 1.0); }
 *     else SurfaceFill(f28, 0, 0);        3 args
 *   }
 *   EntityList_Update(this);                        3-arg callee
 *   f60 = Timer_Elapsed(&f90);             +0x60
 *   if (f44 > 0) {                         +0x44 counter
 *     RECT r = g_rectBase;         static
 *     r.right = f94;  SurfaceFill(f28, &r, <c1>);
 *     r.top = 1; r.right = f68; r.bottom = 3;
 *     SurfaceFill(f28, &r, 0xFF);
 *     r.right = f60;  SurfaceFill(f28, &r, 0xFF00);
 *     r.right = f64;  SurfaceFill(f28, &r, <c4>);
 *   }
 *   f68 = Timer_Elapsed(&f90);
 *   Timer_Elapsed(&f90);
 *   ++f6c;                                 +0x6C frame counter
 *   if (f34) ((UveInput *)f34)->poll();           +0x34  (0x416988)
 */

/* 0x414AA0 is slot [4] of the UveDX vtable, so the row is the class's own
 * member function (the vptr is implicit now, hence pad0 covering +04..+27). */



void UveDX::Update()
{
  if (f40) return;

  f78 = Timer_NowMs(&g_timer);
  if (!f74 || f3F) f74 = f78;
  f70 = f78 - f74;
  f74 = f78;
  f64 = Timer_Elapsed(&timer90.f0);

  if (f3C)
  {
    if (f2C)
    {
      *(int *)((char *)f2C + 0x34) = 0;   /* Chain3::f34 */
      SpriteBlt(f2C, surf28, 0, 0, 0, 0, 1.0);
    }
    else
      Surface_SetColorKey((Surface *)surf28, 0, 0);
  }

  ((UveListOwner *)this)->UveListOwner::Update();   /* R9: shipped direct call @0x40F70C (push this) */
  f60 = Timer_Elapsed(&timer90.f0);

  if (f44 > 0)
  {
    RECT r = { 0, 0, timer90.f4, 4 };
    ((Surface *)surf28)->fillKeyed( &r, 0xFFFFFF);
    r.top = 1;
    r.right = f68;
    r.bottom = 3;
    ((Surface *)surf28)->fillKeyed( &r, 0xFF);
    r.right = f60;
    ((Surface *)surf28)->fillKeyed( &r, 0xFF00);
    r.right = f64;
    ((Surface *)surf28)->fillKeyed( &r, 0xFF0000);
  }

  UveDX_frame(this);
  f68 = Timer_Elapsed(&timer90.f0);
  FrameLimiter_Wait(&timer90.f0);
  ++f6C;

  if (input) ((UveInput *)input)->poll();
}

/* ==== uvedx_frame.cpp ==== */
/* UveDX_frame @0x414C14 - 289 B, 103 instructions, instruction-exact.
 *
 * The present/flip step every frame goes through, and the recovery hinged on
 * identifying the three window helpers, which the earlier note got wrong:
 *
 *   UveDX_GetForm  -> Controls::TWinControl::GetHandle (__fastcall, form in eax)
 *   0x44CB60       -> GetClientRect  (__stdcall, no stack cleanup)
 *   0x44CAB2       -> ClientToScreen (__stdcall, no stack cleanup)
 *
 * So there is ONE RECT, not two: the third call is ClientToScreen on
 * &rc.right, i.e. the standard "map both corners of the client rect into
 * screen space" idiom. That also explains the octet-spaced stack slots the
 * earlier attempt tried to model as a second rectangle.
 *
 *   void UveDX_frame(UveDX *dx)
 *   {
 *     HRESULT hr;
 *     do {
 *       if (dx->fullscreen)                        // +0x5C
 *         hr = ((LPDIRECTDRAWSURFACE4)((Surface *)dx->surf24)->ddsurf)->Flip(0, 1);      // +0x24 -> +0x38, IDDS4 +0x2C
 *       else
 *       {
 *         RECT rc;
 *         GetClientRect(form->Handle, &rc);
 *         ClientToScreen(form->Handle, (POINT *)&rc.left);
 *         ClientToScreen(form->Handle, (POINT *)&rc.right);
 *         hr = ((LPDIRECTDRAWSURFACE4)((Surface *)dx->surf24)->ddsurf)->Blt(&rc, ((LPDIRECTDRAWSURFACE4)((Surface *)dx->surf28)->ddsurf), 0, DDBLT_WAIT, 0);
 *       }                                          // primary is the DEST here,
 *     } while (hr == DDERR_WASSTILLDRAWING);       //   backbuf the source; the
 *                                                  //   push order proves it:
 *     if (hr == DDERR_SURFACELOST)                 //   this=primary (pushed last,
 *     {                                            //   i.e. lowest arg)
 *       UveDX_setDisplayMode(dx, dx->f48, dx->f4C, dx->f50);
 *       hr = ((IDirectDraw4 *)dx->device)->RestoreAllSurfaces();     // IDirectDraw4 +0x64 (slot 25),
 *       if (hr)                                   //   NOT TestCooperativeLevel
 *         UveDX_FatalError(dx, "UveDX::frame()",   //   (slot 26 / +0x68)
 *                          "Cannot restore all surfaces", hr);
 *     }
 *   }
 *
 * The two AnsiString temporaries are argument conversions of the by-value
 * AnsiString parameters of UveDX_FatalError; they are constructed in
 * right-to-left argument order, so the address string is the one that lands in
 * the *first* temporary ([ebp-4]) - naming the arguments in the other order
 * flips which constant is loaded first.
 *
 * Return type is void: the epilogue never touches eax, so the HRESULT is left
 * in whatever register the calls produced.
 */


/* VCL: @TWinControl@GetHandle$qqrv via <vcl.h> */

extern "C" void UveDX_frame(UveDX *dx);
void UveDX_frame(UveDX *dx)
{
  HRESULT hr;
  do
  {
    if (dx->fullscreen)
      hr = ((LPDIRECTDRAWSURFACE4)((Surface *)dx->surf24)->ddsurf)->Flip(0, 1);
    else
    {
      RECT rc;
      GetClientRect((HWND)((TWinControl *)dx->form)->Handle, &rc);
      ClientToScreen((HWND)((TWinControl *)dx->form)->Handle, (POINT *)&rc.left);
      ClientToScreen((HWND)((TWinControl *)dx->form)->Handle, (POINT *)&rc.right);
      hr = ((LPDIRECTDRAWSURFACE4)((Surface *)dx->surf24)->ddsurf)->Blt(&rc, ((LPDIRECTDRAWSURFACE4)((Surface *)dx->surf28)->ddsurf), 0, DDBLT_WAIT, 0);
    }
  } while (hr == DDERR_WASSTILLDRAWING);

  if (hr == DDERR_SURFACELOST)
  {
    UveDX_setDisplayMode(dx, dx->width, dx->height, dx->bpp);
    hr = ((IDirectDraw4 *)dx->device)->RestoreAllSurfaces();
    if (hr)
      UveDX_FatalError(dx, "UveDX::frame()", "Cannot restore all surfaces", hr);
  }
}

/* ==== uvedx_fadeto.cpp ==== */
/* UveDX::fadeTo() - the gamma-ramp fade the shipped image names but whose code
 * ILINK32 dropped.
 *
 * Evidence (shipped .data pool 0x453776-0x4537e5, immediately after the
 * UveDX::frame() literals and before Animator::process()):
 *
 *   "UveDX::fadeTo()"  "Cannot get GammaControl interface"
 *   "UveDX::fadeTo()"  "Cannot get Gamma ramp"
 *   "UveDX::fadeTo()"  "Cannot set Gamma ramp"
 *
 * - three separate copies of the diagnostic name (BCC32 5.3 pools one entry
 *   per literal occurrence, never deduplicating), so the body made exactly
 *   three UveDX_FatalError calls with the same first argument;
 * - no code in the shipped image references any of the six strings, and no
 *   imm32 in the shipped file points at them: the function was never linked,
 *   its literals survived only because BCC32 pools a translation unit's
 *   string literals into the unit's _DATA segment as a whole;
 * - the IID_IDirectDrawGammaControl GUID is NOT in the shipped .data: dead
 *   code pulls nothing, so the dxguid member was never resolved - which is
 *   why this dead body may name the GUID without changing the link.
 *
 * The function therefore has no address, no manifest row and no verifiable
 * instruction sequence; only its pooled literals are observable.  Kept dead
 * (nothing references it), exactly like the shipped link left it.
 */

void __cdecl UveDX_fadeTo(UveDX *dx, int r, int g, int b)
{
  IDirectDrawGammaControl *gamma = 0;
  DDGAMMARAMP ramp;
  HRESULT hr;
  hr = ((LPDIRECTDRAWSURFACE4)((Surface *)dx->surf24)->ddsurf)->QueryInterface(
        IID_IDirectDrawGammaControl, (void **)&gamma);
  if (hr)
    UveDX_FatalError(dx, "UveDX::fadeTo()", "Cannot get GammaControl interface", (int)hr);
  hr = gamma->GetGammaRamp(0, &ramp);
  if (hr)
    UveDX_FatalError(dx, "UveDX::fadeTo()", "Cannot get Gamma ramp", (int)hr);
  for (int i = 0; i < 256; i++)
  {
    if (ramp.red[i] > r) ramp.red[i] -= 1; else if (ramp.red[i] < r) ramp.red[i] += 1;
    if (ramp.green[i] > g) ramp.green[i] -= 1; else if (ramp.green[i] < g) ramp.green[i] += 1;
    if (ramp.blue[i] > b) ramp.blue[i] -= 1; else if (ramp.blue[i] < b) ramp.blue[i] += 1;
  }
  hr = gamma->SetGammaRamp(0, &ramp);
  if (hr)
    UveDX_FatalError(dx, "UveDX::fadeTo()", "Cannot set Gamma ramp", (int)hr);
  gamma->Release();
}

/* ==== viewport.cpp ==== */
/* Viewport_ResetToFull @0x414D38 = UveDX::resetViewport - instruction-exact.
 * Class model: the shared viewdecl.h UveDX (backbuf = surf28 +0x28, viewport
 * rect viewX..viewH +0x80) and Surface (attachClipper, w/h +0x18/+0x1C). */

void UveDX::resetViewport(void *rect)
{
  if (!rect)
  {
    viewY = viewX = 0;
    viewW = ((Surface *)surf28)->w;
    viewH = ((Surface *)surf28)->h;
    rect = &viewX;
  }
  ((Surface *)surf28)->attachClipper(rect);
}

/* ==== uvedx_playanim.cpp ==== */
/* UveDX::playAnim @0x414D80 - 404 B, 134 instructions - instruction-exact.
 *
 *   void UveDX::playAnim(AnsiString file, int argA, int argB)   // cdecl member
 *   {
 *     Animator anim(this, AnsiString(0), 0);   // ON THE STACK at [ebp-0x48]
 *     int timer[2];                            // [ebp-0x78]
 *     Timer_SlotInit(timer, 0);
 *     anim.reqA = argA;  anim.reqB = argB;      // +0x20 / +0x24
 *     Animator_open(&anim, file);
 *     if (!anim.frameLim)  Timer_SlotInit(timer, f94);        // +0x28 test, +0x94 arg
 *     else                 Timer_SlotInit(timer, anim.frameLim);
 *     do {
 *       if (input) { ((UveInput *)input)->poll();
 *                    if (Pressed(input->key[0x45])) return; }  // +0x34, +0x45 bit 0x80
 *       Animator_Process(&anim);
 *       UveDX_frame(this);
 *       if (fullscreen) SpriteBlt(primary, backbuf, 0,0,0,0, 1.0);  // +0x5C,+0x24,+0x28
 *       FrameLimiter_Wait(timer);
 *     } while (!anim.done);                    // +0x18
 *   }
 *
 * Facts that decide the match (all measured):
 *   1. it is a cdecl MEMBER of UveDX, not the free function the C model claims:
 *      `mov ebx,[ebp+8]` happens BEFORE __InitExceptBlockLDTC, the §76 fingerprint,
 *      and every global access is then `[ebx+0xNN]` with the UveDX offsets.
 *   2. the 2nd parameter is a by-value AnsiString: prologue pair
 *      `lea edx,[ebp+0xC] / lea eax,[ebp+0xC] / call 0x44C008` (§70).
 *   3. the Animator must be a real 3-level class chain (LNode -> UveBase -> Animator)
 *      constructed by its own ctor call: that is what emits the `add [eH],3` after
 *      the call and the matching `sub [eH],3` before each of the two dtor sites.
 *   4. the 3rd ctor argument is `AnsiString(0)` built at [ebp-0x4C] through
 *      AnsiString(int) @0x44C090 (eax = &dst, edx = 0), and the `push 0` in front
 *      of it is the ctor's 4th argument, not part of the string conversion.
 *   5. the frame-interval branch is written NEGATED (`if (!anim.frameLim) ...
 *      else ...`): that is what makes BCC test the memory operand directly
 *      (`cmp dword [ebp-0x20],0 / jne <else>`) and leave the f94 arm inline.
 *   6. the early exit is `return`, not `break`: the binary carries TWO copies of
 *      the teardown (the inline one after the key test, which does not store
 *      eH+0x10, and the loop-exit one, which does).
 *   7. the key test is `Pressed(x) = (x & 0x80) != 0` as an inlined helper -
 *      `test BYTE [edx+0x45],0x80 / setne cl / and ecx,1 / test cl,cl` (§72a: the
 *      setcc home is `cl` only for a helper's return value).
 *   8. registers: ebx = this, esi = the EH frame ([ebp-0x70]) - esi because edi is
 *      not needed at all; the timer sits lowest at [ebp-0x78], frame 0x78.
 */


extern "C" void Animator_open(Animator *a, AnsiString s);

static inline bool Pressed(unsigned char v) { return (v & 0x80) != 0; }

void UveDX::playAnim(AnsiString file, int argA, int argB)
{
  Animator anim(this, AnsiString(0), 0);
  int timer[2];
  Timer_SlotInit(timer, 0);
  anim.f20 = argA;   /* R15 U2: reqA@+0x20 == f20 */
  anim.f24 = argB;   /* R15 U2: reqB@+0x24 == f24 */
  Animator_open(&anim, file);
  if (!anim.f28)   /* R15 U2: frameLim@+0x28 == f28 */
    Timer_SlotInit(timer, timer90.f4);
  else
    Timer_SlotInit(timer, anim.f28);   /* R15 U2 */
  do
  {
    if (input)
    {
      ((UveInput *)input)->poll();
      if (Pressed(((UveInput *)input)->keys[1]   /* +0x45 */))
        return;
    }
    anim.Animator::Update();   /* R9: shipped direct call @0x415648 (lea/push this), qualified suppresses virtual */
    UveDX_frame(this);
    if (fullscreen)
      SpriteBlt(surf24, surf28, 0, 0, 0, 0, 1.0);
    FrameLimiter_Wait(timer);
  } while (!anim.done);
}
/* the Animator body is not part of this row - only its construction shape is */

/* ROUND 4 (merge-lane, the stub-race fix): the empty out-of-line dtor
 * definition is DELETED.  As the earlier-linked COMDEF of @Animator::$bdtr
 * (unit_form1y.obj, 5th) it beat animator_ctor.cpp's real 229-B row body
 * (unit_tlist3.obj, 14th), so the exe placed a 79-B empty dtor where the
 * shipped has the real one @0x415460.  Declared, not defined - exactly like
 * this file's own ctor fix above ("the 177-byte duplicate made the COMDAT
 * winner flip between links").  The row's EH and the 2 direct calls in
 * UveDX_playAnim bind to the real body now. */
/* Animator::Animator is owned by animator_ctor.cpp (the shipped row is 298 B); this
 * 177-byte duplicate made the COMDAT winner flip between links.  Declared, not defined. */

#undef win
#undef primary
#undef backbuf
#undef f94


/* ==== sprclass.cpp ==== */



Sprite::Sprite(void *dx, int x_, int y_, int frame) : UveBase(dx)
{
  x = x_;
  y = y_;
  chain = (void *)frame;
  c36 = 0;
  c37 = 0;
  tick = 0;
  scale = 1.0;
  memset(base, 0, 0x64);
  *(int *)base = 100;
}
/* ~Sprite moved inline-empty into sprite.hpp: the shipped image carries no
 * @Sprite::$bdtr out-of-line body (every slot-0 stub is the trivial shape). */

/* ==== sprite_step.cpp ==== */



void Sprite::Update()
{
  void *fxParams = 0;
  int ox, oy;

  if (!this->chain || this->c25)
    return;
  ox = this->c24 ? this->x : this->x - ((UveDX *)this->owner)->f54;
  oy = this->c24 ? this->y : this->y - ((UveDX *)this->owner)->scroll;
  if (this->onScreen())
  {
    if (*(int *)(this->base + 4))   /* f34 = +0x34 */
      fxParams = this->base + 0x0;   /* f30 = +0x30 */
    SpriteBlt(this->chain, ((UveDX *)this->owner)->surf28, ox, oy, 0, fxParams, this->scale);
    if (((UveDX *)this->owner)->f44 > 1)
      ((Surface *)this->chain)->debugDraw(ox, oy);
  }

  this->tick++;
  if (((Surface *)this->chain)->frames <= this->tick)
  {
    this->tick = 0;
    if (!((Surface *)this->chain)->next)
      this->disposed = 1;
    else
      this->chain = (Surface *)((Surface *)this->chain)->next;
  }
}

/* R10: the C wrapper _Sprite_step is DELETED - all 15 call sites now issue the
 * qualified non-virtual member call directly (shipped sites are push-this calls
 * to this row; no shipped site reads eax afterwards). */

/* ==== sprite_hit.cpp ==== */
/* x2s */
extern "C" char Sprite_hit(void *spriteA, void *spriteB);
inline int *maxsel(int *a, int *b) { return *a > *b ? a : b; }
inline void boxFor(Surface *p, int x, int y, int &cx, int &cy, int &rx, int &ry)
{
    cx = x - p->hotX + p->w / 2;
    cy = y - p->hotY + p->h / 2;
    rx = (int)((p->w / 2) * p->scale);
    ry = (int)((p->h / 2) * p->scale);
}
struct Pt { int x, y; };
extern "C" char Sprite_hit(void *spriteA, void *spriteB)
{
    Pt c, ra, cb, rb;
    boxFor((Surface *)((Sprite *)spriteA)->chain, ((Sprite *)spriteA)->x, ((Sprite *)spriteA)->y, c.x, c.y, ra.x, ra.y);
    boxFor((Surface *)((Sprite *)spriteB)->chain, ((Sprite *)spriteB)->x, ((Sprite *)spriteB)->y, cb.x, cb.y, rb.x, rb.y);
    if (c.x + ra.x < cb.x - rb.x || c.y + ra.y < cb.y - rb.y ||
        c.x - ra.x > cb.x + rb.x || c.y - ra.y > cb.y + rb.y)
        return 0;
    int dist = (c.x - cb.x) * (c.x - cb.x) + (c.y - cb.y) * (c.y - cb.y);
    int dr = *maxsel(&ra.x, &ra.y) + *maxsel(&rb.x, &rb.y);
    return dist < dr * dr;
}


/* ==== animator_ctor.cpp ==== */
/* R19b A1(b) respelt animator_ctor.cpp: canonical ctor+dtor bodies verbatim
 * except Items/Count property spellings -> Get(i)/FCount (same codegen);
 * include set respelt to animator_nc.hpp (declared-only TList/AnsiString). */

extern "C" void Animator_open(Animator *a, AnsiString s);

Animator::Animator(void *dx, AnsiString s, int n) : UveBase(dx)
{
  f14 = 0;
  f18 = 0;
  f30 = 0;
  f34 = 0;
  f44 = n;
  f20 = f24 = 0;
  f1C = ((UveDX *)owner)->surf28;
  f2C = new TList;
  if (s != 0)
    Animator_open(this, s);
}

#define frames (*(TList **)&f2C)
Animator::~Animator()
{
  for (int i = 0; i < frames->Count; i++)   /* respelt: Count property = read FCount */
  {
    delete (Sound *)frames->Items[i];   /* R35 E1: frames list holds Sounds (animator_process case 3) */   /* respelt: Items[i] property = read Get */
  }
  { if (frames) delete frames; frames = 0; }
}
#undef frames

/* ==== animator_open.cpp ==== */
/* 0x415564 Animator::open(AnsiString) - 226 B, instruction-exact.
 *
 * Found with probe/search.py: the frame-count doubling must be the compound
 * assignment a->f44 *= 2; the plain a->f44 = a->f44 * 2 makes BCC32 fold it
 * to an in-place shl dword ptr [ebx+0x44],1, which the binary does not do
 * (it emits load / add edx,edx / store).
 *
 * Opens the animation through UveFileManager_AddFile(owner->fileMgr, name, 0)
 * (call target 0x411758) and reads width/height/frame-size as three 4-byte
 * TStream::Read calls (Delphi register convention, vtable slot 1).
 */
/* R19b A1(b): vcl.h dropped */

class TStreamX
{
public:
  virtual void v0();
  virtual int __fastcall Read(void *buf, int count);
};


struct UveFileManager;
   /* R19b A1(b): respelt decl (was uvedecl.h) */
/* UveFileManager_AddFile: uvedecl.h */

extern "C" void Animator_open(Animator *a, AnsiString name)
{
  if (a->f34) ::operator delete((char *)a->f34);
  a->f30 = (TStreamX *)UveFileManager_AddFile((UveFileManager *)*(void **)((char *)a->owner + 0x38), name, 0);
  ((TStreamX *)a->f30)->Read(&a->f3C, 4);
  ((TStreamX *)a->f30)->Read(&a->f40, 4);
  ((TStreamX *)a->f30)->Read(&a->f28, 4);
  if (a->f44 == 0)
    a->f44 = (a->f3C + 1) * (a->f40 + 1) + a->f40 * 4;
  a->f34 = ::operator new[](a->f44 * 2);
  a->f44 *= 2;
  a->f14 = 0;
  a->f18 = 0;
}

/* ==== animator_process.cpp ==== */
/* 0x415648 Animator::update() - 947 B */



extern "C" Sound *UveSound_LoadWav(Sound *snd, UveDX *dx, AnsiString name);
extern "C" void Animator_Convert565(int unused, unsigned short *p);


void Animator::Update()
{
  char *dst;
  char *d;
  int rowStride;
  int n;
  int op;
  int ms;
  int args[2];
  int idx;
  int back;
  unsigned short count;
  char flag;
  Sound *snd;
  DDSURFACEDESC2 desc;
  char wavName[256];
  if (!stream) return;
  for (;;)
  {
    stream->Read(&op, 4);
    switch (op)
    {
    case 3:
      stream->Read(wavName, 256);
      sounds->Add(new Sound(owner, AnsiString(wavName)));
      continue;
    case 4:
      stream->Read(args, 8);
      flag = args[1];
      snd = (Sound *)sounds->Items[args[0]];
      if (((UveDX *)snd->owner)->b3D)
      {
        snd->Stop();
        snd->Rewind();
        snd->Play(flag);
      }
      continue;
    case 5:
      {
        stream->Read(&idx, 4);
        ((Sound *)sounds->Items[idx])->Stop();
        continue;
      }
    case 2:
      {
        stream->Read(&ms, 4);
        UveDX_wait((UveDX *)owner, ms);
        continue;
      }
    case 0:
      ::operator delete(buf);
      done = 1;
      { if (stream) delete (TFileStream *)stream; stream = 0; }
      return;
    case 1:
      {
        stream->Read(&n, 4);
        if (n >= bufsize)
          UveDX_FatalError(owner, "Animator::process()",
                           "Frame size bigger than buffer!", n);
        stream->Read(buf, n);
        cursor = (char *)buf;
        if (((UveDX *)owner)->pixfmt == 0x235)
          Animator_Convert565((int)this, (unsigned short *)cursor);
        {
          int rc;
          desc.dwSize = sizeof(desc);
          while ((rc = ((LPDIRECTDRAWSURFACE4)dx->ddsurf)->Lock(0, &desc, 0, 0))
                 == DDERR_WASSTILLDRAWING);
          {
            rowStride = desc.lPitch / 2;
            if (!rc)
            {
              dst = (char *)desc.lpSurface;
              dst += 2 * (f24 * rowStride + f20);
              d = dst;
              for (;;)
              {
                unsigned short run = *(unsigned short *)cursor;
                cursor += 2;
                if (run > 0x8000)
                {
                  back = 0x10000 - run;
                  dst += 2 * (back * rowStride);
                  d = dst;
                  continue;
                }
                if (run == 0x8000)
                {
                  ((LPDIRECTDRAWSURFACE4)((Surface *)((UveDX *)owner)->surf28)->ddsurf)->Unlock(0);
                  return;
                }
                d += 2 * run;
                {
                  count = *(unsigned short *)cursor;
                  cursor += 2;
                  memcpy(d, cursor, 2 * count);
                  back = 2 * count;
                  cursor += back;
                  d += back;
                }
              }
            }
          }
        }
        return;
      }
    default:
      continue;
    }
  }
}

/* R9: Animator_Process C wrapper deleted - sole caller (UveDX::playAnim) respelled
 * to the qualified non-virtual member call (shipped site is lea/push direct call). */

/* ==== tilelayer.cpp ==== */
/* TileLayer - the tile-engine helper the shipped image names but whose code
 * ILINK32 dropped.
 *
 * Evidence (shipped .data pool 0x453827-0x453887, between the
 * Animator::process() literals and the UveSound ctor literals - i.e. this
 * source sat in the same translation unit as Animator::process, after it):
 *
 *   "New "  "x"  " tile layer, ("  ","  ")-("  ","  "), tile size "
 *   "x"  "."  "TileLayer::Set()"  "Tile falls outside valid region"
 *
 * The first nine are the pieces of one concatenated log line - BCC32 5.3
 * pools one entry per literal occurrence, so the source read
 *
 *   "New " + <w> + "x" + <h> + " tile layer, (" + <x1> + "," + <y1> +
 *   ")-(" + <x2> + "," + <y2> + "), tile size " + <tw> + "x" + <th> + "."
 *
 * (note the duplicated "," and "x" pool entries - per-occurrence pooling).
 * The last two are a TileLayer::Set() diagnostic: a FatalError-style call
 * pair naming the method and the region check that failed.
 *
 * No code in the shipped image references any of these strings (no imm32
 * anywhere in the file points at them) - the functions were never linked.
 * Kept dead here, exactly like the shipped link left them; only the pooled
 * literals are observable, so there is no manifest row to verify.
 */

struct TileLayer
{
  void *owner;
  int w, h;             /* layer size in tiles */
  int x1, y1, x2, y2;   /* valid region */
  int tw, th;           /* tile size in pixels */
  int tiles[1];
};

void __cdecl TileLayer_LogNew(TileLayer *tl)
{
  Log_Write(tl->owner,
    "New " + IntToStr(tl->w) + "x" + IntToStr(tl->h) +
    " tile layer, (" + IntToStr(tl->x1) + "," + IntToStr(tl->y1) +
    ")-(" + IntToStr(tl->x2) + "," + IntToStr(tl->y2) +
    "), tile size " + IntToStr(tl->tw) + "x" + IntToStr(tl->th) + ".");
}

void __cdecl TileLayer_Set(TileLayer *tl, int x, int y, int tile)
{
  if (x < 0 || y < 0 || x >= tl->w || y >= tl->h ||
      x * tl->tw < tl->x1 || y * tl->th < tl->y1 ||
      x * tl->tw >= tl->x2 || y * tl->th >= tl->y2)
    UveDX_FatalError(tl->owner, "TileLayer::Set()",
                     "Tile falls outside valid region", -1);
  tl->tiles[y * tl->w + x] = tile;
}

/* ==== animator_convert565.cpp ==== */
/* Animator_Convert565 @0x4159FC - 77 B, 32 instructions. BYTE-EXACT from C++.
 *
 * First of the hand-written TASM primitives recovered as C++ source. The
 * function re-packs a run-length stream of 16-bit pixels from 16-5-6-5 to
 * 5-5-5, and its shape is a nested sentinel loop:
 *
 *   void Animator_Convert565(int unused, unsigned short *p)
 *   {
 *     for (;;)
 *     {
 *       unsigned short v;
 *       do
 *         v = *p++;
 *       while (v > 0x8000);            // skip literal pixels until a command
 *       if (v == 0x8000)               // 0x8000 terminates the stream
 *         break;
 *       unsigned short count = *p++;   // run length
 *       for (int i = 0; i < count; i++)
 *       {
 *         *p = (unsigned short)((*p & 0x1F) | ((*p & 0xFFE0) << 1));
 *         p++;
 *       }
 *     }
 *   }
 *
 * Two details are load-bearing and were both needed to reach the original bytes:
 *
 *  - the loop index must be an **int**, not an `unsigned short`. With a 16-bit
 *    index BCC32 emits an extra `cmp bx,dx / jbe` zero-trip guard before the
 *    body; the original jumps straight to the bottom test
 *    (`xor edx,edx / jmp <test>`), which is what a 32-bit index compared against
 *    the zero-extended `unsigned short` count produces (`movzx ecx,bx`);
 *  - the `|` operands must be written `(*p & 0x1F) | ((*p & 0xFFE0) << 1)`. The
 *    original masks the *low* copy into cx (`and cx,0FFE0h`) and the *high* copy
 *    into si (`and si,1Fh`) then `or si,cx`; the other operand order swaps those
 *    two registers.
 *
 * Parameter 1 is never read - the original loads only `[ebp+0Ch]`.
 */
extern "C" void Animator_Convert565(int unused, unsigned short *p);
void Animator_Convert565(int unused, unsigned short *p)
{
  (void)unused;
  for (;;)
  {
    unsigned short v;
    do
      v = *p++;
    while (v > 0x8000);
    if (v == 0x8000)
      break;
    unsigned short count = *p++;
    for (int i = 0; i < count; i++)
    {
      *p = (unsigned short)((*p & 0x1F) | ((*p & 0xFFE0) << 1));
      p++;
    }
  }
}


/* ==== uvesound_ctor.cpp ==== */
/* UveSound::UveSound(void*) @0x415A4C - 673 B (0x2A1), 221 instructions.
 * EQUAL(code) AND EQUAL(norm) - the first row built against the REAL dsound.h.
 *
 *   UveSound::UveSound(void *dx) : UveBase(dx)
 *   {
 *     ds = 0;                                    // +0x14 IDirectSound*
 *     primary = 0;                               // +0x18 IDirectSoundBuffer*
 *     WAVEFORMATEX fmt;
 *     DSBUFFERDESC desc;
 *     HRESULT hr;                                // declared, not initialised
 *     Log_Write(owner, "Creating UveSound object...");
 *     hr = DirectSoundCreate(0, &ds, 0);
 *     if (hr) { ds = 0; return; }
 *     hr = ds->SetCooperativeLevel(((TWinControl *)((UveDX *)owner)->form)->Handle, 2);
 *     if (hr) UveDX_FatalError(owner, "UveSound::UveSound()",
 *                              "Cannot set cooperative level", hr);
 *     memset(&desc, 0, sizeof desc);
 *     desc.dwSize = sizeof desc;
 *     desc.dwFlags = DSBCAPS_PRIMARYBUFFER;
 *     hr = ds->CreateSoundBuffer(&desc, &primary, 0);
 *     if (hr) UveDX_FatalError(owner, "UveSound::UveSound()",
 *                              "Cannot create primary buffer", hr);
 *     memset(&fmt, 0, sizeof fmt);
 *     fmt.wFormatTag = WAVE_FORMAT_PCM;
 *     fmt.nChannels = 2;
 *     fmt.nSamplesPerSec = 22050;
 *     fmt.wBitsPerSample = 16;
 *     fmt.nBlockAlign = (fmt.wBitsPerSample / 8) * fmt.nChannels;
 *     fmt.nAvgBytesPerSec = fmt.nBlockAlign * fmt.nSamplesPerSec;
 *     hr = primary->SetFormat(&fmt);
 *     if (hr) UveDX_FatalError(owner, "UveSound::UveSound()",
 *                              "Cannot set primary buffer format", hr);
 *   }
 *
 * `<dsound.h>` + `<windows.h>` from the real DX7 SDK give the interfaces, the
 * two descriptor structs and `DirectSoundCreate` directly - the COM vtable slots
 * that the notes could only guess at (`[edx+0xC]` CreateSoundBuffer,
 * `[ecx+0x18]` SetCooperativeLevel, `[ecx+0x38]` SetFormat) come out of the
 * header, and `IDirectSound`'s slot order is what proves the three offsets.
 *
 * Four shape findings, 205/221 -> 221/221:
 *
 *  1. `WAVEFORMATEX fmt;` is declared BEFORE `DSBUFFERDESC desc;`.  BCC32 assigns
 *     stack slots in reverse declaration order, so the original's layout
 *     (desc at [ebp-0x78], fmt at [ebp-0x54]) only appears if fmt is declared
 *     first.  Both are declared at the top of the body, not where they are used.
 *  2. the member initialisers for +0x14/+0x18 are body assignments
 *     (`ds = 0; primary = 0;`), not an init list - otherwise BCC32 closes an EH
 *     region after the base sub-objects.
 *  3. the failure path is an early `return` after `ds = 0`, not an `else` block:
 *     the original jumps straight to the epilogue (`jmp 0x28f`, past the final
 *     state write), which is what a `return` inside a ctor compiles to.
 *  4. `HRESULT hr;` is declared at the top and assigned at each call.  With
 *     `HRESULT hr = DirectSoundCreate(...)` BCC32 emits an extra
 *     `mov WORD PTR [ebp-0x30],0x8` right after the call (the declaration's own
 *     EH region closing), which was the last remaining instruction.
 *
 * The vptr stores for all three classes (LNode 0x4506A8, UveBase 0x4506B8,
 * UveSound 0x455ED8) come from the inline default ctors and are address-masked;
 * `[ebp-0x24]` is the live-temporary counter, and 0x14/0x20/0x2C/0x38 are the
 * four AnsiString-bearing statement regions.
 */








/* TWinControl::Handle comes from <vcl.h> / VCL35.LIB */
/* Log_Write via UveDX::log macro */

UveSound::UveSound(void *dx) : UveBase(dx)
{
  ds = 0;
  primary = 0;
  WAVEFORMATEX fmt;
  DSBUFFERDESC desc;
  HRESULT hr;
  Log_Write(owner, "Creating UveSound object...");
  hr = DirectSoundCreate(0, &ds, 0);
  if (hr)
  {
    ds = 0;
    return;
  }
    hr = ds->SetCooperativeLevel((HWND)((TWinControl *)((UveDX *)owner)->form)->Handle, 2);
    if (hr)
      UveDX_FatalError(owner, "UveSound::UveSound()", "Cannot set cooperative level", hr);
    memset(&desc, 0, sizeof desc);
    desc.dwSize = sizeof desc;
    desc.dwFlags = DSBCAPS_PRIMARYBUFFER;
    hr = ds->CreateSoundBuffer(&desc, &primary, 0);
    if (hr)
      UveDX_FatalError(owner, "UveSound::UveSound()", "Cannot create primary buffer", hr);
    memset(&fmt, 0, sizeof fmt);
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 2;
    fmt.nSamplesPerSec = 22050;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = (fmt.wBitsPerSample / 8) * fmt.nChannels;
    fmt.nAvgBytesPerSec = fmt.nBlockAlign * fmt.nSamplesPerSec;
    hr = primary->SetFormat(&fmt);
    if (hr)
      UveDX_FatalError(owner, "UveSound::UveSound()", "Cannot set primary buffer format", hr);
}


/* ==== uvesound_dtor.cpp ==== */
/* 0x415CF0 (UveSound) and 0x416180 (Sound) — scalar deleting destructors.
 *
 * Shape proven byte-identical:
 *   - a base class whose (empty) virtual destructor contributes EH state 1;
 *   - the COM buffer pointer at +0x14, released in the destructor body;
 *   - one extra member with a trivial (empty) destructor making EH state 2;
 *   - the virtual destructor is what the vtable slot 0 points at, so BCC32
 *     generates the deleting form (flags in [ebp+0xC], operator delete).
 *
 * The trivial-destructor member is a shape requirement only: it emits no code,
 * it just puts the second destructible sub-object in the local-destructor table
 * exactly like the original.
 */
struct IDSBuffer
{
  virtual int QueryInterface();
  virtual int AddRef();
  virtual __stdcall int Release();
};


UveSound::~UveSound() { if (com) ((IDSBuffer *)com)->Release(); }

extern "C" void UveSound_free(UveSound *s);
void UveSound_free(UveSound *s) { delete s; }

/* ==== sound_ctor.cpp ==== */
/* Sound::Sound(void *dx, AnsiString name)  --  the WAV loader, @0x415D50.
 * 1070 bytes, 324 instructions, frame 0xD0.  EQUAL(code) with the harness:
 *
 *   ./agent_verify.sh /tmp/r8/loadwav @Sound@$bctr$qpv17System@AnsiString \
 *                     0x415D50 1070
 *
 * The export is the CONSTRUCTOR of the third class in the LNode -> UveBase ->
 * Sound chain (three vptr stores 0x4506A8 / 0x4506B8 / 0x455EC4 plus the two
 * inline base ctors), called from Assets_LoadAll for every +608..+660 sound.
 * `this` is [ebp+8], the by-value AnsiString at [ebp+0x10] (self copy-ctor at
 * insn 9-11, dtor at the end), the sound system is UveDX+0x30 and the .dat
 * manager is UveDX+0x38.
 *
 * Shape notes (all measured, each one is worth instructions):
 *
 *  1. The DirectSound gate tests the *member chain*
 *     `((UveSoundSys *)((UveDX *)owner)->surf2)->ds == 0` - `owner` is the
 *     inherited member, not the `dx` parameter: the binary re-reads
 *     `[ebp+8]+0xC` at every one of the three sites (insn 39, 66, 194).
 *  2. The warning path is an early `return` (jmp to 0x41616B, past the final
 *     state write) and leaves the dead `mov WORD [esi+0x10],0x14` at 0x415E29.
 *  3. `UveFileManager_AddFile`'s name parameter must be **AnsiString by
 *     value**: `name.c_str()` costs 5 instructions (BCB5's c_str() is
 *     `Data ? Data : ""`), a by-value AnsiString only `mov ecx,[ebp+0x10] /
 *     push ecx`.
 *  4. `hdr` is read through `*(int *)(hdr + 40)` twice (the log line and
 *     dwBufferBytes) - there is NO `int dataSize` local in the original: both
 *     uses are memory reads inside the 44-byte buffer at [ebp-0xD0].
 *  5. `desc.lpwfxFormat = &fmt;` is assigned BEFORE `memcpy(&fmt, hdr + 20, 14)`
 *     (14 bytes, i.e. WAVEFORMATEX minus cbSize), and bits-per-sample is
 *     `8 * (fmt.nBlockAlign / fmt.nChannels)`.
 *  6. Lock/Unlock are the real IDirectSoundBuffer slots (+0x2C / +0x4C), the
 *     six Lock out-params are declared `void *p1, *p2; DWORD n1, n2;` in that
 *     order (slots -0x60/-0x64/-0x68/-0x6C), and the tail is
 *     `{ if (file) delete file; }` - braces around the `if`.
 *  7. The `+` chain must spell the numeric conversion EXPLICITLY:
 *     `... + AnsiString(*(int *)(hdr + 40)) + " bytes ."`.  The implicit form
 *     (`+ *(int *)(hdr + 40) +`) makes BCC32 re-derive the operand as
 *     `lea edx,[ebp-0x14]` where the binary reuses the ctor's eax
 *     (`mov edx,eax`) - the 89/90 "8B C2" wall seen in Assets_LoadAll /
 *     Intro_Play.  With the explicit cast the whole function matches.
 *  8. Two declaration shapes decide the register allocation:
 *       - `TFileStream *file = 0;` at the top (with the assignment at the use
 *         site) is the only spelling that keeps `file` in EBX; without the
 *         zero initialiser it is spilled to [ebp-0x70] (5 uses, frame 0xD4),
 *         and with the declaration moved to its first use it also loses the
 *         register.
 *       - `HRESULT hr;` must stay UNINITIALISED: `HRESULT hr = 0;` moves the
 *         EH frame base from ESI to [ebp-0x40] and drops a whole saved
 *         register (317 instructions).
 *     Together they give the original's colouring: ESI = EH frame,
 *     EBX = owner then file, EDI = hr / the vtable scratch.  Neither register
 *     is addressable from source; they are what `= 0` and a plain declaration
 *     buy.
 *  9. `HRESULT hr2 = 0;` after the AddFile statement is a *spacer*: BCC32
 *     closes a statement-level EH region for an initialised declaration
 *     (`mov WORD [esi+0x10],0x14` at 0x415E49).  The original's region there
 *     must come from a declaration inside that statement; a dead initialised
 *     scalar reproduces it exactly (no store, no frame slot).  Dropping it
 *     loses that one instruction; the type of the spacer is irrelevant.
 */

struct UveDX;









/* Log_Write via UveDX::log macro in apidecl.h */
struct UveFileManager;

Sound::Sound(void *dx, AnsiString name) : UveBase(dx)
{
  void *ptr1, *ptr2;
  DWORD bytes1, bytes2;
  DSBUFFERDESC desc;
  WAVEFORMATEX fmt;
  char hdr[44];
  HRESULT hr;
  TFileStream *file = 0;

  buf = 0;
  if (((UveSoundSys *)((UveDX *)owner)->surf2)->ds == 0)
  {
    Log_Write(owner, "Warning: DirectSound object not available, skipping sound load");
    return;
  }
  file = (TFileStream *)UveFileManager_AddFile((UveFileManager *)((UveDX *)owner)->files, name, 0);
  HRESULT hr2 = 0;                       /* EH-region spacer, see note 9 */
  file->Read(hdr, sizeof hdr);
  Log_Write(owner, "Loading sound file [" + name + "], "
                   + AnsiString(*(int *)(hdr + 40)) + " bytes .");
  memset(&desc, 0, sizeof desc);
  desc.dwSize = sizeof desc;
  desc.dwFlags = 0x10042;
  desc.dwBufferBytes = *(int *)(hdr + 40);
  desc.lpwfxFormat = &fmt;
  memcpy(&fmt, hdr + 20, 14);
  fmt.wBitsPerSample = 8 * (fmt.nBlockAlign / fmt.nChannels);
  fmt.cbSize = 0;
  hr = ((UveSoundSys *)((UveDX *)owner)->surf2)->ds->CreateSoundBuffer(&desc, &buf, 0);
  if (hr)
    UveDX_FatalError(owner, "Sound::Sound()", "Cannot create sound buffer", hr);
  hr = buf->Lock(0, 0, &ptr1, &bytes1, &ptr2, &bytes2, 2);
  if (hr)
    UveDX_FatalError(owner, "Sound::Sound()", "Cannot lock sound buffer", hr);
  file->Read(ptr1, *(int *)(hdr + 40));
  buf->Unlock(ptr1, bytes1, ptr2, bytes2);
  { if (file) delete file; }
}

/* ==== sound_dtor.cpp ==== */
/* IDSBuffer is defined in uvesound_dtor.cpp, earlier in this TU (R65 split). */
Sound::~Sound() { if (buf) ((IDSBuffer *)buf)->Release(); }

extern "C" void Sound_free(Sound *s);
void Sound_free(Sound *s) { delete s; }

/* ==== sound_isplaying_exact.cpp ==== */
/* Sound_IsPlaying @0x4161E0 - 56 B, 29 instructions. EXACT (EQUAL(code)).
 *   ./agent_verify.sh /tmp/r15/smallrows/sip Sound_IsPlaying 0x4161E0 56
 *   -> orig 29 insn / 56 B | ours 29 insn / 56 B, 29/29 equal.
 *
 * Reconstructed straight from the TASM oracle (asm/uve_small.asm
 * _Sound_IsPlaying); no C++ existed for this row.
 *
 * Shape, one instruction group per source line:
 *
 *   push ebp / mov ebp,esp / push ecx        <- `DWORD status;` (one frame dword)
 *   mov eax,[ebp+8]                          <- free function, arg0 -> eax
 *   mov edx,[eax+0xc]                        <- snd->owner
 *   cmp byte [edx+0x3d],0 / jne has          <- if (!snd->owner->flag3d) return 0;
 *   xor eax,eax / pop ecx / pop ebp / ret       (fall-through is the FALSE exit)
 *   mov edx,[eax+0x14] / test edx,edx / jne  <- if (!snd->com) return 0;
 *   xor eax,eax / pop ecx / pop ebp / ret       (com is loaded into edx ONCE and
 *                                                reused as the call's `this`, so
 *                                                the guard is a REGISTER test;
 *                                                do NOT write `(int)snd->com`
 *                                                here -- that gives the memory
 *                                                compare + a reload: 58 B, 23/29)
 *   lea ecx,[ebp-4] / push ecx               <- &status
 *   push edx / mov eax,[edx] / call [eax+0x24]  <- com->GetStatus(&status)
 *   test byte [ebp-4],1 / setne al / and eax,1 <- return (status & 1) != 0;
 *                                                (bool return materialises the
 *                                                 byte test + setne + and 1)
 *
 * Notes:
 *  - 0x24 is DX7 IDirectSoundBuffer::GetStatus(LPDWORD); the shipped
 *    <dsound.h> reproduces Borland's COM `this`-as-arg0 push order exactly, as
 *    it did for Sound_PlayAt.
 *  - `&status` (not `DWORD status = 0`) is what produces `lea ecx,[ebp-4]`; the
 *    slot is reserved by `push ecx`, the compiler's single-dword frame idiom.
 *  - `(status & 1) != 0` must stay a masked test: `(status & 1) == 1`,
 *    `status & 1` as an implicit bool, or `(status << 31)` all change the
 *    3-instruction tail.
 *  - As a member (`bool Sound::IsPlaying()`, this = [ebp+8]) the code is
 *    byte-identical; a free function is used here because that is how
 *    entitylist/sound call sites reach it (arg0 = the UveSound).
 */




extern "C" bool Sound_IsPlaying(Sound *snd);   /* R15 U3: was POD UveSound* (C linkage: name unchanged) */
bool Sound_IsPlaying(Sound *snd)   /* R15 U3: was POD UveSound* */
{
  if (!((SoundOwner *)snd->owner)->flag3d)   /* R15 U3: was POD owner */
    return 0;
  if (!snd->buf)   /* R15 U3: POD com@+0x14 == Sound buf */
    return 0;
  DWORD status;
  snd->buf->GetStatus(&status);
  return (status & 1) != 0;
}


/* ==== input_ctor.cpp ==== */
/* UveInput::UveInput(void *dx, int flags)  @0x416218 - 1576 B / 502 instructions */


/* TWinControl::Handle comes from <vcl.h> / VCL35.LIB */





#define di   ((IDirectInputA *)diObj)
#define kbd  ((IDirectInputDeviceA *)kbDev)
#define mouse ((IDirectInputDeviceA *)mouseDev)
#define sensitivity sens
#define UveDXOwner UveDX
UveInput::UveInput(void *dx, int flags) : UveBase(dx)
{
  int hr;
  diObj = 0;
  kbDev = 0;
  mouseDev = 0;
  useKbd = (flags & 1) != 0;
  useMouse = (flags & 2) != 0;
  hr = DirectInputCreateA((HINSTANCE)HInstance, 0x700, (IDirectInputA **)&diObj, 0);
  if (hr)
    UveDX_FatalError(owner, "Input::Input()", "Cannot create DirectInput object", hr);
  if (useKbd)
  {
    hr = di->lpVtbl->CreateDevice(di, GUID_SysKeyboard, (IDirectInputDeviceA **)&kbDev, 0);
    if (hr)
      UveDX_FatalError(owner, "Input::Input()", "Cannot create keyboard device", hr);
    hr = kbd->lpVtbl->SetDataFormat(kbd, &c_dfDIKeyboard);
    if (hr)
      UveDX_FatalError(owner, "Input::Input()", "Cannot set keyboard format", hr);
    hr = kbd->lpVtbl->SetCooperativeLevel(kbd, ((TWinControl *)((UveDX *)owner)->form)->Handle, 6);
    if (hr)
      UveDX_FatalError(owner, "Input::Input()", "Cannot set keyboard cooperative level", hr);
    hr = kbd->lpVtbl->Acquire(kbd);
    if (hr)
      UveDX_FatalError(owner, "Input::Input()",
        "Cannot aquire keyboard (don't put this application in the background while it's loading)", hr);
  }
  if (useMouse)
  {
    hr = di->lpVtbl->CreateDevice(di, GUID_SysMouse, (IDirectInputDeviceA **)&mouseDev, 0);
    if (hr)
      UveDX_FatalError(owner, "Input::Input()", "Cannot create mouse device", hr);
    hr = mouse->lpVtbl->SetDataFormat(mouse, &c_dfDIMouse);
    if (hr)
      UveDX_FatalError(owner, "Input::Input()", "Cannot set mouse format", hr);
    hr = mouse->lpVtbl->SetCooperativeLevel(mouse, ((TWinControl *)((UveDX *)owner)->form)->Handle, 5);
    if (hr)
      UveDX_FatalError(owner, "Input::Input()", "Cannot set mouse cooperative level", hr);
    DIPROPDWORD prop;
    prop.diph.dwSize = sizeof prop;
    prop.diph.dwHeaderSize = sizeof prop.diph;
    prop.diph.dwObj = 0;
    prop.diph.dwHow = 0;
    prop.dwData = 0;
    hr = mouse->lpVtbl->SetProperty(mouse, DIPROP_DWORD, &prop.diph);
    if (hr)
      UveDX_FatalError(owner, "Input::Input()", "Cannot set mouse axis property to absolute", hr);
    hr = mouse->lpVtbl->Acquire(mouse);
    if (hr)
      UveDX_FatalError(owner, "Input::Input()", "Cannot aquire mouse", hr);
  }
  memset(keys, 0, sizeof keys);
  poll();
  setPos(((UveDX *)owner)->width / 2, ((UveDX *)owner)->height / 2, 0);
  top = left = 0;
  right = ((UveDX *)owner)->width;
  bottom = ((UveDX *)owner)->height;
  sensitivity = 1.0;
}
/* the destructor row (178 B) lives in uveinput_dtor.cpp, which releases the
 * DirectInput object and the two devices at +0x248/+0x24C/+0x250.  Defining
 * an empty body here would win the duplicate-symbol race - this unit comes
 * first in build.sh - and cost the row, exactly like ~Surf (Update 21). */

#undef di
#undef kbd
#undef mouse
#undef sensitivity
#undef UveDXOwner
void __uve_dead_empty() { (void)""; }

/* ==== uveinput_dtor.cpp ==== */
/* 0x416840 — UveInput scalar deleting destructor (178 B).
 *
 * Releases three DirectInput devices at +0x248 / +0x24C / +0x250:
 * the first is the DirectInput object, the two others are the mouse and
 * keyboard devices (Unacquire = vtable slot 8, Release = slot 2).
 * Same EH shape trick as the sound classes: base with empty virtual dtor
 * (EH state 1) plus a trivial-dtor member (EH state 2).
 */
struct IDInputDevice
{
  virtual int QueryInterface();
  virtual int AddRef();
  virtual __stdcall int Release();
  virtual int m3();
  virtual int m4();
  virtual int m5();
  virtual int m6();
  virtual int m7();
  virtual __stdcall int Unacquire();
};

UveInput::~UveInput()
{
  if (((IDInputDevice *)diObj))
  {
    if (((IDInputDevice *)kbDev)) { ((IDInputDevice *)kbDev)->Unacquire(); ((IDInputDevice *)kbDev)->Release(); }
    if (((IDInputDevice *)mouseDev)) { ((IDInputDevice *)mouseDev)->Unacquire(); ((IDInputDevice *)mouseDev)->Release(); }
    ((IDInputDevice *)diObj)->Release();
  }
}

extern "C" void UveInput_free(void *p) { delete (UveInput *)p; }   /* apidecl.h */

/* ==== uveinput_edge.cpp ==== */
/* a method: `this` is the input object, whose key table sits at +0x44.
 * Same body, no self parameter (UNIT_LAYOUT Update 42). */
char UveInput::edge()
{
  char *p = (char *)this;
  int i = 0;
  p += 0x44;
  do
  {
    bool pressed = (p[0] & 0x80) && !(p[0x100] & 0x80);
    if (pressed)
      return 1;
    i++;
    p++;
  } while (i < 256);
  return 0;
}

/* ==== uveinput.cpp ==== */



void UveInput::waitPress()
{
  while (!edge())
    poll();
}

extern "C" void UveInput_waitRelease(void *input)   /* apidecl.h signature */
{
  bool released = false;
  while (!released)
  {
    released = true;
    ((UveInput *)input)->poll();
    for (int i = 0; i < 256; i++)
    {
      bool down = (((UveInput *)input)->keys[i] & 0x80) != 0;
      if (down) released = false;
      else      released = released;
    }
  }
}

/* ==== uveinput_poll.cpp ==== */
/* 0x416988 UveInput_poll - 297 B, instruction-exact.
 *
 * Built against the self-contained DirectInput subset in dinput_min.h, using
 * DIRECTINPUT_VERSION 0x0300 semantics: the game calls DirectInputCreateA and
 * overwrites a 16-byte DIMOUSESTATE, so the v1 device interface (Acquire at
 * slot 7, GetDeviceState at slot 9) is the one that matches.
 *
 * Keyboard: copy keys -> prev, then read 256 bytes of device state; on failure
 * re-acquire the device.
 *
 * Mouse: read 16 bytes of DIMOUSESTATE, accumulate the deltas scaled by the
 * sens, then clamp x into [left, right] and y into [top, bottom] —
 * the four ints at +0x14..+0x20 are a rectangle, not two per-axis bounds
 * (getting that wrong was what kept this function unmatched).
 */


#define kbd ((IDirectInputDevice *)kbDev)
#define mouse ((IDirectInputDevice *)mouseDev)
void UveInput::poll()
{
  if (useKbd)
  {
    memcpy(prev, keys, 0x100);
    if (kbd->lpVtbl->GetDeviceState(kbd, 0x100, keys))
      kbd->lpVtbl->Acquire(kbd);
  }
  if (useMouse)
  {
    DIMOUSESTATE prevState = mouseState;
    if (mouse->lpVtbl->GetDeviceState(mouse, 0x10, &mouseState))
      mouse->lpVtbl->Acquire(mouse);
    else
    {
      x += (mouseState.lX - prevState.lX) * sens;
      y += (mouseState.lY - prevState.lY) * sens;
      z += (mouseState.lZ - prevState.lZ) * sens;
      if (x < left) x = left;
      if (x > right) x = right;
      if (y < top) y = top;
      if (y > bottom) y = bottom;
    }
  }
}

#undef kbd
#undef mouse

/* ==== uveinput_setpos.cpp ==== */
/* R75: setPos split verbatim from uveinput.cpp (was first in that file).
 * Shipped slot is after UveInput_poll (@0x416AB4 vs poll @0x416988);
 * included in eng_uveinput.cpp after uveinput_poll.cpp. No literals. */

UveInput *UveInput::setPos(int x_, int y_, int z_)
{
  x = (double)x_;
  y = (double)y_;
  z = (double)z_;
  return this;
}

/* ==== font_ctor.cpp ==== */
/* 0x416AD0 SpriteFont::SpriteFont(void *dx, AnsiString prefix) - 705 B, 217 instructions.
 * EQUAL(code).
 *
 * The whole row was one instruction (playbook 13b / 74b, the "write the RAW
 * operand and let the compiler build the temporary" lever):
 *
 *   orig 71 lea edx,[ebx+0x21] / 72 lea eax,[ebp-0x10] / 73 call AnsiString(int)
 *   orig 74 inc [esi+0x1c] / 75 xor eax,eax / 76 mov [ebp-0x14],eax
 *   orig 77 lea edx,[ebp-0x10]        <- re-derives the temp's ADDRESS
 *   ours      74 mov edx,eax          <- reuses the ctor's return value
 *
 * `path = prefix + "_" + AnsiString(i + 33) + ".bmp";` hands the constructor's
 * `eax` straight to `operator+`.  Dropping the explicit conversion and letting
 * the `int` convert implicitly -
 *
 *   path = prefix + "_" + (i + 33) + ".bmp";
 *   -> AnsiString::AnsiString(int) @0x44C090  (the object file references
 *      @System@AnsiString@$bctr$qqri, i.e. the same callee the binary calls)
 *
 * - makes BCC allocate the temporary itself and address it with a fresh
 * `lea edx,[ebp-0x10]`, exactly as in `UveDX_HResultToString` (74b).  The other
 * four diff groups of the row were jump displacements that fell out of this one.
 *
 * Frame facts: EH frame base [ebp-0x44] (esi), state WORD at [esi+0x10], temp
 * counter at [esi+0x1c]; six destructed AnsiString temporaries
 * (-0x8 "_", -0xc, -0x10 int, -0x14, -0x18 ".bmp", -0x1c) plus the persistent
 * `path` at -0x4.  glyphs[] at +0x14, tracking +0x190, spaceW +0x194,
 * avgW +0x198, avgH +0x19C; the file manager hangs off owner+0x38.
 */
#include <new.h>   /* placement new */

#pragma link "VCL35.LIB"

/* R15 small: struct UveDXX DELETED - viewdecl.h UveDX files@+0x38 below */


SpriteFont::SpriteFont(void *dx, AnsiString prefix) : UveBase(dx)
{
  AnsiString path;
  tracking = 1;
  spaceW = 10;
  avgW = 0;
  avgH = 0;
  int loaded = 0;
  for (int i = 0; i < 95; i++)
  {
    glyphs[i] = 0;
    path = prefix + "_" + (i + 33) + ".bmp";
    if (((UveFileManager *)((UveDX *)owner)->files   /* R15 small: was UveDXX */)->FindFile(path))
    {
      glyphs[i] = new Surface(owner, path);
      ((Surface *)glyphs[i])->setAnchor(0);
      avgW += ((Surface *)glyphs[i])->w;
      avgH += ((Surface *)glyphs[i])->h;
      loaded++;
    }
  }
  avgH /= loaded;
  avgW /= loaded;
  spaceW = (int)(avgW * 0.75f);
}


/* ROUND 6 (merge lane): the SurfaceX allocation vehicle is GONE.  The glyph
 * loop now news the real Surface directly: same 0x40 allocation, the same
 * `push 0x40 / call @$bnew / push path / push dx / push temp / call ctor`
 * site bytes (the call target is link-normalized in the row verifier), and
 * the vehicle's own records die with it: the 136-B @SurfaceX::$bctr comdat,
 * @$xt$8SurfaceX, @$xt$p8SurfaceX and its DC/ECT riders.  The w/h reads stay
 * at the same offsets (+0x18/+0x1C - identical in both views).  The shipped
 * image carries no SurfaceX xt anywhere: its glyph sites reference the
 * Surface records. */

/* ==== font_dtor.cpp ==== */
/* 0x416D98 SpriteFont::~SpriteFont (scalar deleting destructor) - 159 B, 55 instructions.
 * EQUAL(code) in this TU, and robust: the same rows stays EQUAL(code) with a
 * near-identical twin destructor (`Font0`, same body) placed AHEAD of it in the
 * same translation unit - the exact configuration that flips the old
 * `if ((Glyph *)this->glyphs[i]) delete (Glyph *)this->glyphs[i];` spelling from 53 to 55 (playbook 36).
 *
 * The last edit op was the DEAD `mov edx,[ebp+0x8]` of playbook 54:
 *
 *   orig 14 mov eax,[ebp+0x8] / 15 mov eax,[eax+ebx*4+0x14] / 16 test eax,eax
 *   orig 17 je / 18 mov edx,[ebp+0x8]   <- dead reload of `this`
 *   orig 19 mov esi,eax                 <- reuses the value already in eax
 *
 * Both halves of that pair need `(Glyph *)this->glyphs[i]` to be *evaluated twice* (once in
 * the guard, once in the delete operand) while the element load itself is CSE'd:
 * the guard must test the loaded VALUE (`mov eax,[...] / test eax,eax`), which
 * needs the array subscript spelled out in the `if`, and the delete must be
 * re-evaluated from `(Glyph *)this->glyphs[i]` - which happens only when the assignment and
 * the `delete` are the body of that same `if`.  Braces around the pair are the
 * one thing that breaks it: `if ((Glyph *)this->glyphs[i]) { p = (Glyph *)this->glyphs[i]; delete p; }`
 * compiles to the identical stream PLUS a `mov WORD PTR [ebp-0x1c],0x0` EH-state
 * write (5 bytes, which then truncates the 159-byte window - playbook 36').
 * The comma operator keeps it brace-free:
 *
 *   if ((Glyph *)this->glyphs[i]) p = (Glyph *)this->glyphs[i], delete p;
 *
 * `Glyph *p;` MUST be declared outside the loop (inside it, the EH state word is
 * re-stored every iteration and the body is 6 bytes too long).
 *
 * Frame: `push ebx / push esi`, `mov eax,<tbl> / call __InitExceptBlockLDTC`,
 * state WORD at ebp-0x1c (8 entry, 0x20 before the virtual dtor call, 0x14
 * after), temp counter at ebp-0x10 seeded with 2 - one per `E` member.
 */

/* MERGE-LANE round 2 (record kill): the polymorphic Glyph view is gone - its
 * @Glyph@3 record + vtable were ours-only.  The delete site casts to UveBase
 * (surviving polymorphic type): the deleting-dtor call sequence is identical;
 * only the per-function DC-table xt pointer changes (@$xt$Glyph ->
 * @$xt$UveBase), which is ungated .data. */

SpriteFont::~SpriteFont()
{
  Surface *p;
  for (int i = 0; i < 0x5f; i++)
  {
    if ((Surface *)this->glyphs[i]) p = (Surface *)this->glyphs[i], delete p;
    this->glyphs[i] = 0;
  }
}

/* ==== measuretext.cpp ==== */
/* 0x416E38 MeasureText (SpriteFont::measure) - 194 B, 66 instructions, EXACT(code).
 *
 * Rebuilt from the real C++Builder 3 headers.  A cdecl free function: the
 * object comes from the stack (`mov edi,[ebp+0x8]`) and the `AnsiString`
 * argument is a by-value copy constructed in place at `[ebp+0xC]` (0x44C008,
 * dtor counter at `[ebp-0x8]`, saved `fs:0` at `[ebp-0x24]`, frame `-0x28`).
 *
 *   int measure(SpriteFont *f, AnsiString text)
 *   {
 *     int w = -f->tracking;                     // +0x190: per-glyph spacing
 *     int c;
 *     GSpr *g;
 *     int gw;
 *     for (int i = 1; i <= text.Length(); i++)          // Length 0x44C214
 *     {
 *       c = text[i];                      // Unique 0x44BF4C + inline Data[i-1]
 *       if (c == ' ') { w += f->spaceW; continue; }       // +0x194: space advance
 *       if (c < 0x21 || c > 0x7f) continue;
 *       if ((g = f->glyphs[c - 0x21]) != 0)             // glyphs at +0x14
 *       {
 *         gw = g->w + f->tracking;            // glyph width at +0x18
 *         w += gw;
 *       }
 *     }
 *     return w;
 *   }
 *
 * Three shape rules were needed, each measured (probe/zm2 .. zm10):
 *
 *  1. NOTHING may be declared inside the loop body.  A body-scope declaration
 *     makes our BCC32 5.3 emit an EH state pair around the body
 *     (`mov WORD [ebp-0x14],8` ... `,0`) that the original does not have - so
 *     `c`, `g` and `gw` are all declared (uninitialised) before the loop and
 *     only assigned inside.  Body-scope declarations cost 30+ diffs; hoisting
 *     them drops the body to 5.
 *  2. the glyph fetch must be an assignment *in the condition*
 *     (`if ((g = f->glyphs[c - 0x21]) != 0)`): that alone takes it 5 -> 3
 *     because the glyph then lands in edx with the width in eax, as the
 *     original does.
 *  3. the width sum needs a named intermediate (`gw = g->w + f->tracking; w += gw;`):
 *     the last 3 diffs (`mov ecx,[edx+0x18]` vs `mov eax,...`) disappear.  The
 *     `w += (g->w + f->tracking)` and reversed-operand forms keep the ecx choice.
 *
 * The "no declarations in the loop body" trigger is real but not universal:
 * hoisting AddFile's `Entry *e` out of its loop makes that body *worse*
 * (103 diffs vs 20), so apply the rule per function by measurement, not by
 * reflex.  See VCL_HOWTO.md for the measured trigger table.
 */

int SpriteFont::measure(AnsiString text)
{
  int w = -tracking;
  int c;
  UveGlyph *g;
  int gw;
  for (int i = 1; i <= text.Length(); i++)
  {
    c = text[i];
    if (c == ' ') { w += spaceW; continue; }
    if (c < 0x21 || c > 0x7f) continue;
    if ((g = (UveGlyph *)glyphs[c - 0x21]) != 0)
    {
      gw = g->w + tracking;
      w += gw;
    }
  }
  return w;
}

/* ==== drawtext.cpp ==== */

#pragma link "VCL35.LIB"



extern "C" void DrawText_Centered(void *font_, void *dest_, int x, int y, AnsiString text, int align)
{
  int c;
  Surface *g;

  if (align == 6)
    x -= ((SpriteFont *)font_)->measure(text) / 2;
  if (align == 2)
    x -= ((SpriteFont *)font_)->measure(text);
  for (int i = 1; i <= text.Length(); i++)
  {
    c = text[i];
    if (c == ' ') { x += ((SpriteFont *)font_)->spaceW; continue; }
    if (c < 0x21 || c > 0x7f) continue;
    g = (Surface *)((SpriteFont *)font_)->glyphs[c - 0x21];
    if (g)
    {
      SpriteBlt(g, (Surface *)dest_, x, y, 0, 0, 1.0);
      x += g->w + ((SpriteFont *)font_)->tracking;
    }
  }
}

/* Tail VCL dtors pulled naturally by TFont / TBitmap / TFileStream */
void __uve_dead_tfont(Graphics::TFont *f) { delete f; }
