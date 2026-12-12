/* Uve.h - Universal Visual Engine (UVE) declarations shared by Uve.cpp and Unit1.cpp. */
#ifndef UVE_H
#define UVE_H

#include <stdlib.h>
#include <windows.h>
#include <mmreg.h>
#include <dsound.h>
#include <vcl.h>
#include "DirectX.h"

/* ---- Root intrusive list & node hierarchy ------------------------------- */

template<class T> class dlink
{
public:
  dlink() : prev(0), next(0) {}
  virtual ~dlink() {}
  T *prev;                              /* +0x04 */
  T *next;                              /* +0x08 */
};

class UveBase : public dlink<UveBase>
{
public:
  UveBase(void *dx) : owner(dx), disposed(0) {}
  virtual void Update() {}
  void *owner;                          /* +0x0C */
  union { bool disposed; unsigned char dead; };   /* +0x10 */
};

typedef dlink<UveBase> LNode;

template<class T> class dlist
{
public:
  dlist() : a(0), b(0) {}
  ~dlist();
  void *add(T *N);
  void *insert(T *NN, T *E);
  void remove(T *N);
  int count();
  void clear();
  union { int a; T *head; };            /* +0x14 */
  union { int b; T *tail; };            /* +0x18 */
};
typedef dlist<UveBase> P;

class UveListOwner : public UveBase
{
public:
  UveListOwner(void *dx) : UveBase(dx) {}
  UveListOwner() : UveBase(0) {}
  virtual void Update();
  P anchor;                             /* +0x14 */
};

class UveBase0
{
public:
  UveBase0() : f04(0), f08(0) {}
  virtual ~UveBase0() {}
  int f04;                              /* +0x04 */
  int f08;                              /* +0x08 */
};

struct ListNode
{
  void *vmt;                            /* +0x00 */
  ListNode *prev;                       /* +0x04 */
  ListNode *next;                       /* +0x08 */
};

class List
{
public:
  ListNode *head;                       /* +0x00 */
  ListNode *tail;                       /* +0x04 */
  int count() { return ((dlist<UveBase> *)this)->count(); }
  void clear() { ((dlist<UveBase> *)this)->clear(); }
  void Remove(ListNode *N) { ((dlist<UveBase> *)this)->remove((UveBase *)N); }
};

struct ListIter
{
  void **anchor;
  void *cur;
  ListIter(void *a)
  {
    anchor = (void **)a;
    cur = *anchor;
  }
  operator void *() const { return cur; }
  void *operator*() const { return cur; }
  ListIter &operator++()
  {
    cur = *(void **)((char *)cur + 8);
    return *this;
  }
};


/* ---- Timers & random state --------------------------------------------- */

extern "C" int Timer_SlotInit(int *slot, int value);
extern "C" void RandInit(int *r, int mn, int mx, int cur, int dir);

class QPTimer
{
public:
  QPTimer();
  double secPerTick;                    /* +0x00 */
  unsigned char valid;                  /* +0x08 */
};

struct RandState
{
  int mn, mx, cur, dir;
  RandState(int a, int b, int c, int d) { RandInit((int *)this, a, b, c, d); }
};

struct TimerSlotUV
{
  int f0, f4;
  TimerSlotUV() { Timer_SlotInit((int *)this, 0); }
};

/* ---- Core engine forward declarations ---------------------------------- */

struct UveFileManager;
class GameController;
class Messenger;
class Sound;

/* ---- Background, Surface, SurfaceChain, UveDX -------------------------- */

class Background : public UveBase
{
public:
  Background(void *dx) : UveBase(dx) { warpX = -1; warpY = -1; scrollPos = 0; shake = 0; }
  virtual void Update();
  int warpX;                            /* +0x14 */
  int warpY;                            /* +0x18 */
  int scrollPos;                        /* +0x1C */
  int shake;                            /* +0x20 */
};

#pragma pack(push, 4)
class Surface : public UveBase
{
public:
  __cdecl Surface(void *dx);
  __cdecl Surface(void *dx, AnsiString file);
  __cdecl Surface(void *dx, int w, int h);
  virtual ~Surface();
  void setAnchor(int mode);
  int attachClipper(void *rect);
  int fillKeyed(void *rect, unsigned color);
  int probeColorKey(int color);
  int debugDraw(int x, int y);
  union { void *self; void *next; };    /* +0x14 */
  int w, h, hotX, hotY;
  union { int f40; int frames; };       /* +0x28 */
  double scale;                         /* +0x2C */
  int flags;                            /* +0x34 */
  void *ddsurf;                         /* +0x38 */
  void *clipper;                        /* +0x3C */
  void __cdecl LoadBMP(AnsiString file, int x, int y);
  void createBack();
  void createPrimary();
};
#pragma pack(pop)

struct Surf
{
  void *vptr;
  int f4, f8;
  void *owner;
  char pad10[4];
  void *next;                           /* +0x14 */
  int w;                                /* +0x18 */
  int h;                                /* +0x1C */
  int hotX;                             /* +0x20 */
  int hotY;                             /* +0x24 */
  int frames;                           /* +0x28 */
  double scale;                         /* +0x2C */
};

class SurfaceChain : public UveBase
{
public:
  SurfaceChain(void *dx) : UveBase(dx) {}
  SurfaceChain(void *dx, AnsiString base);
  virtual ~SurfaceChain();
  void * __fastcall Get(int i);
  void setAnchorAll(int mode);
  void setScale(double scale);
  void relink(char mode, int start, int end);
  void *list;                           /* +0x14 */
  int count;                            /* +0x18 */
};

class SurfList
{
public:
  virtual void Grow();
  void **items;                         /* +0x04 */
  int count;                            /* +0x08 */
  int capacity;                         /* +0x0C */
  int __fastcall Add(void *item);
};

class SurfaceChainX : public UveBase
{
public:
  __cdecl SurfaceChainX(void *dx, AnsiString base);
  virtual ~SurfaceChainX();
  SurfList *list;                       /* +0x14 */
  int count;                            /* +0x18 */
  void __cdecl load(AnsiString base);
};

class Anchors
{
public:
  Anchors() : head(0), tail(0) {}
  ~Anchors() {}
  void *head;                           /* +0x00 */
  void *tail;                           /* +0x04 */
};

class TStringsX
{
public:
  virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3();
  virtual void v4(); virtual void v5(); virtual void v6(); virtual void v7();
  virtual void v8(); virtual void v9(); virtual void v10(); virtual void v11();
  virtual void v12();
  virtual int __fastcall Add(AnsiString s);
};

class UveDX : public UveListOwner
{
public:
  UveDX(void *win, char fs, int w, int h, int bpp);
  virtual ~UveDX();
  void createSoundSys();
  virtual void Update();
  void Tick() { Update(); }
  void *form;                           /* +0x1C */
  void *device;                         /* +0x20  IDirectDraw4* */
  void *surf24;                         /* +0x24  primary surface */
  void *surf28;                         /* +0x28  backbuf */
  void *f2C;                            /* +0x2C  debug chain */
  void *surf2;                          /* +0x30  sound system */
  unsigned char *input;                 /* +0x34 */
  union { UveFileManager *fileMgr; void *files; };   /* +0x38 */
  unsigned char f3C;                    /* +0x3C */
  unsigned char b3D;                    /* +0x3D */
  char pad3E[0x3F - 0x3E];
  unsigned char f3F;                    /* +0x3F */
  unsigned char f40;                    /* +0x40 */
  int f44;                              /* +0x44 */
  int width;                            /* +0x48 */
  int height;                           /* +0x4C */
  int bpp;                              /* +0x50 */
  int f54;                              /* +0x54  scrollX */
  int scroll;                           /* +0x58  scrollY */
  unsigned char fullscreen;             /* +0x5C */
  char pad5d[0x60 - 0x5D];
  int f60, f64, f68;                    /* +0x60..+0x68 */
  union { int f6C; int tick108; };      /* +0x6C */
  int f70, f74, f78;                    /* +0x70..+0x78 */
  int pixfmt;                           /* +0x7C */
  int viewX, viewY, viewW, viewH;       /* +0x80..+0x8F */
  TimerSlotUV timer90;                  /* +0x90 */
  void *f98;                            /* +0x98 */
  void playAnim(AnsiString name, int a, int b);
  void resetViewport(void *rect);
  void __cdecl HResultToString(AnsiString ctx, AnsiString msg, HRESULT hr);
  inline void log(AnsiString msg)
  {
    if (f98)
    {
      TStringsX **pp = (TStringsX **)((char *)f98 + 0x130);
      (*pp)->Add(msg);
    }
  }
};
typedef UveDX DXx;

struct Snd;
struct Form1
{
  void Intro_Play();
  char pad0[0xc8];
  void *brush;                          /* +0xC8 */
  char padCC[0x1e0 - 0xcc];
  union { UveDX *uv; DXx *dx; };        /* +0x1E0 */
  UveListOwner *f1E4;                   /* +0x1E4 */
  UveListOwner *f1E8;                   /* +0x1E8 */
  UveListOwner *f1EC;                   /* +0x1EC */
  unsigned char f1F0;                   /* +0x1F0 */
  unsigned char f1F1;                   /* +0x1F1 */
  unsigned char f1F2;                   /* +0x1F2 */
  char pad2[0x20C - 0x1F3];
  void *spr20c;                         /* +0x20C */
  char pad3[0x250 - 0x210];
  void *spr250;                         /* +0x250 */
  void *spr254;                         /* +0x254 */
  char pad4[0x260 - 0x258];
  Snd *snd260;                          /* +0x260 */
  char pad264[0x2B4 - 0x264];
  unsigned char f2B4;                   /* +0x2B4 */
};


/* ---- Sprites, fonts, animator, input ----------------------------------- */

class Sprite : public UveBase
{
public:
  Sprite(void *dx, int x, int y, int frame);
  virtual void Update();
  int x, y;                             /* +0x14, +0x18 */
  union { void *chain; void *spritePtr; };   /* +0x1C */
  int tick;                             /* +0x20 */
  union { unsigned char c36; unsigned char c24; };   /* +0x24 */
  union { unsigned char c37; unsigned char c25; };   /* +0x25 */
  char pad[2];
  double scale;                         /* +0x28 */
  char base[0x64];                      /* +0x30 */
  bool onScreenX()
  {
    if (!chain) return false;
    int lx = c24 ? x : x - ((UveDX *)owner)->f54;
    lx -= ((Surface *)chain)->hotX;
    return (lx >= 0 && lx < ((UveDX *)owner)->width)
        || (lx + ((Surface *)chain)->w >= 0 && lx + ((Surface *)chain)->w < ((UveDX *)owner)->width);
  }
  bool onScreenY()
  {
    if (!chain) return false;
    int ly = c24 ? y : y - ((UveDX *)owner)->scroll;
    ly -= ((Surface *)chain)->hotY;
    return (ly >= 0 && ly < ((UveDX *)owner)->height)
        || (ly + ((Surface *)chain)->h >= 0 && ly + ((Surface *)chain)->h < ((UveDX *)owner)->height);
  }
  bool onScreen() { return onScreenX() && onScreenY(); }
};

struct UveGlyph { char pad[0x18]; int w; };

class SpriteFont : public UveBase
{
public:
  SpriteFont(void *dx, AnsiString prefix);
  virtual ~SpriteFont();
  int measure(AnsiString text);
  void *glyphs[0x5F];                   /* +0x14 .. +0x18F */
  int tracking;                         /* +0x190 */
  int spaceW;                           /* +0x194 */
  int avgW;                             /* +0x198 */
  int avgH;                             /* +0x19C */
};

class Animator : public UveBase
{
public:
  Animator(void *dx, AnsiString s, int n);
  virtual ~Animator();
  virtual void Update();
  void *f14;                            /* +0x14 */
  union { unsigned char f18; unsigned char done; };   /* +0x18 */
  char pad19[0x1C - 0x19];
  union { void *f1C; Surface *dx; };    /* +0x1C */
  int f20, f24, f28;                    /* +0x20..+0x28 */
  union { void *frames; void *f2C; TList *sounds; };   /* +0x2C */
  union { void *f30; TStream *stream; };               /* +0x30 */
  union { void *f34; void *buf; };                     /* +0x34 */
  union { char *cursor; int f38; };                    /* +0x38 */
  int f3C, f40;                                        /* +0x3C, +0x40 */
  union { int f44; int bufsize; };                     /* +0x44 */
};

class UveInput : public UveBase
{
public:
  UveInput(void *dx, int arg);
  virtual ~UveInput();
  void poll();
  char edge();
  UveInput *setPos(int x_, int y_, int z_);
  void waitPress();
  int left, top, right, bottom;         /* +0x14..+0x20 */
  double sens;                          /* +0x24 */
  double x, y, z;                       /* +0x2C/+0x34/+0x3C */
  unsigned char keys[256];              /* +0x44 */
  unsigned char prev[256];              /* +0x144 */
  unsigned char useMouse, useKbd;       /* +0x244, +0x245 */
  void *diObj, *kbDev, *mouseDev;       /* +0x248..+0x250 */
  DIMOUSESTATE mouseState;              /* +0x254 */
};

/* ---- Sound & file manager ---------------------------------------------- */

struct ISoundCom
{
  virtual void __stdcall v0();  virtual void __stdcall v1();  virtual void __stdcall v2();
  virtual void __stdcall v3();  virtual void __stdcall v4();  virtual void __stdcall v5();
  virtual void __stdcall v6();  virtual void __stdcall v7();  virtual void __stdcall v8();
  virtual void __stdcall v9();  virtual void __stdcall v10(); virtual void __stdcall v11();
  virtual void __stdcall v12(int a, int b, int c);
  virtual void __stdcall v13(int a);
  virtual void __stdcall v14(); virtual void __stdcall v15(); virtual void __stdcall v16();
  virtual void __stdcall v17();
  virtual void __stdcall v18();
};

struct SoundOwner { char pad0[0x3d]; unsigned char flag3d; };

#define soundOwner ((SoundOwner *)owner)
#define sndOwner ((UveDX *)owner)

struct UveSoundSys
{
  char pad[0x14];
  IDirectSound *ds;                     /* +0x14 */
};

class UveSound : public UveBase
{
public:
  UveSound(void *dx);
  virtual ~UveSound();
  union { ISoundCom *com; IDirectSound *ds; };   /* +0x14 */
  IDirectSoundBuffer *primary;                   /* +0x18 */
  void play()
  {
    if (soundOwner->flag3d)
    {
      if (soundOwner->flag3d && com) com->v18();
      if (com) com->v13(0);
      if (soundOwner->flag3d && com) com->v12(0, 0, 0);
    }
  }
  void playLoop()
  {
    if (soundOwner->flag3d)
    {
      if (soundOwner->flag3d && com) com->v18();
      if (com) com->v13(0);
      if (soundOwner->flag3d && com) com->v12(0, 0, 1);
    }
  }
  void stop()
  {
    if (soundOwner->flag3d && com) com->v18();
  }
};

class Sound : public UveBase
{
public:
  Sound(void *dx, AnsiString name);
  ~Sound();
  IDirectSoundBuffer *buf;              /* +0x14 */
  void Stop();
  void Rewind();
  void Play(char &loop);
};

inline void Sound::Stop()   { if (sndOwner->b3D && (int)buf) buf->Stop(); }
inline void Sound::Rewind() { if ((int)buf) buf->SetCurrentPosition(0); }
inline void Sound::Play(char &loop)
{
  if (sndOwner->b3D && (int)buf) buf->Play(0, 0, loop ? 1 : 0);
}

class UveFileManager : public UveBase
{
public:
  UveFileManager(void *dx);
  virtual ~UveFileManager();
  void CheckFile(AnsiString name);
  void WriteWad(AnsiString name);
  bool FindFile(AnsiString name);
  union { unsigned char packed; unsigned char flag14; };  /* +0x14 */
  char pad15[3];
  AnsiString path;                                        /* +0x18 */
  union { unsigned char f1C; unsigned char flag1C; };     /* +0x1C */
  char pad1d[3];
  union { TList *entries; TList *files; };                /* +0x20 */
};

TFileStream *UveFileManager_AddFile(UveFileManager *fm, AnsiString name, long *size);
extern "C" void UveFileManager_LoadDat(UveFileManager *fm, AnsiString path);

/* ---- Shared engine & game API prototypes ------------------------------- */

#define List_Append(L, N) (((dlist<UveBase> *)(L))->add((UveBase *)(N)))
#define List_InsertAfter(L, NN, E) (((dlist<UveBase> *)(L))->insert((UveBase *)(NN), (UveBase *)(E)))
#define Log_Write(u, m) (((UveDX *)(u))->log(m))
#define rand32 _lrand
#define ThreadLocal_Init srand

extern "C" void Assets_LoadAll(void *);
extern "C" void DrawText_Centered(void *, void *, int x, int y, AnsiString text, int align);
extern "C" void Hiscore_Insert(GameController *, AnsiString name, int score);
extern "C" void HudMsg_Set(void *, AnsiString msg, int delay, int duration, int blinkDiv);
extern "C" int  Surface_SetColorKey(Surface *, void *rect, int key);
extern "C" void Surface_AttachBackClipper(Surface *s);
extern "C" void UveDX_frame(UveDX *);
extern "C" void UveDX_setDisplayMode(UveDX *, int w, int h, int bpp);
extern "C" void UveDX_wait(UveDX *, int ms);
extern "C" void UveDX_FatalError(void *dx, AnsiString title, AnsiString msg, int hr);
extern "C" void UveInput_create(void *, int flags);
extern "C" void UveInput_waitRelease(void *);
extern "C" bool Sound_IsPlaying(Sound *s);
extern "C" int  Angle256(double dx, double dy);
extern "C" void PingPong(int *v);
extern "C" void State_Set(void *S, int AState, int ADelay);
extern "C" void State_Tick(void *S);
extern "C" void EntityList_Update(void *list);
extern "C" void * __fastcall Sprite_Get(void *chain, int idx);
extern "C" int  SpriteBlt(void *, void *, int x, int y, void *, void *, double scale);
extern "C" char Sprite_hit(void *, void *);
extern "C" int  Timer_NowMs(QPTimer *t);
extern "C" int  Timer_Elapsed(int *slot);
extern "C" int  Timer_NowGlobal(int *timer);
extern "C" int  FrameLimiter_Wait(int *slot);
extern "C" int  Player_CountActive(void *world);
extern "C" void PlayerCollide_Pickups(void *p);
extern "C" void PlayerCollide_Enemies(void *p);
extern "C" void PlayerCollide_Bullets(void *p);
extern "C" void MissileHit_Scan(void *p);
extern "C" void *List_Remove(void *L, void *N);

extern "C" double g_cos[256];
extern "C" double g_sin[256];

#endif /* UVE_H */
